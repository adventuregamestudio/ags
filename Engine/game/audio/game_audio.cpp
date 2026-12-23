//=============================================================================
//
// Adventure Game Studio (AGS)
//
// Copyright (C) 1999-2011 Chris Jones and 2011-2026 various contributors
// The full list of copyright holders can be found in the Copyright.txt
// file, which is part of this source code distribution.
//
// The AGS source code is provided under the Artistic License 2.0.
// A copy of this license can be found in the file License.txt and at
// https://opensource.org/license/artistic-2-0/
//
//=============================================================================
#include "game/audio/game_audio.h"
#include <vector>
#include "ac/game.h"
#include "ac/gamesetup.h"
#include "ac/global_audio.h"
#include "ac/dynobj/scriptobjects.h"
#include "ac/dynobj/dynobj_manager.h"
#include "data/assetmanager.h"
#include "game/audio/soundclip.h"
#include "media/audio/audio_core.h"
#include "platform/base/sys_main.h"
#include "util/path.h"
#include "util/resourcecache.h"

using namespace AGS::Common;
using namespace AGS::Engine;

std::vector<ScriptAudioType> scrAudioTypes;
ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];

ScriptAudioPlayback *create_empty_script_playback()
{
    ScriptAudioPlayback *sc_aplay = new ScriptAudioPlayback();
    ccRegisterManagedObject(sc_aplay, sc_aplay);
    return sc_aplay;
}

bool is_audiotype_allowed_to_play(const ScriptAudioClip *aclip)
{
    // This is a remnant of an old audio logic, where certain audio file types
    // could be disabled by the player's config.
    return usetup.AudioEnabled;
}

std::unique_ptr<SoundClip> load_sound_clip(const AudioPlaySetup &aplay, bool repeat)
{
    const ScriptAudioClip *audioClip = aplay.Clip;
    if (!is_audiotype_allowed_to_play(audioClip))
        return nullptr;
    if (audioClip->fileName.IsEmpty())
        return nullptr;

    AssetPath asset_name = get_audio_clip_assetpath(audioClip->bundlingType, audioClip->fileName);
    const char *ext = ScriptAudioClip::GetExtFromAudioFileType(audioClip->fileType);

    auto soundClip = load_sound_clip(asset_name, ext, repeat);
    if (soundClip != nullptr)
    {
        soundClip->SetClipInfo(audioClip->id, aplay.AudioType, asset_name.Name, audioClip->bundlingType);
        soundClip->SetVolume(audioClip->defaultVolume);
    }
    return soundClip;
}

std::unique_ptr<SoundClip> load_sound_clip(const String &filename, AudioClipBundle bundleType, bool repeat)
{
    AssetPath asset_name = get_audio_clip_assetpath(bundleType, filename);
    auto soundClip = load_sound_clip(asset_name, nullptr, repeat);
    if (soundClip != nullptr)
    {
        soundClip->SetClipInfo(-1, AUDIOTYPE_UNDEFINED, asset_name.Name, bundleType);
        soundClip->SetVolume(100);
    }
    return soundClip;
}

std::unique_ptr<SoundClip> load_sound_clip(const ScriptAudioClip *audioClip, bool repeat)
{
    return load_sound_clip(AudioPlaySetup(audioClip), repeat);
}

// Sound cache, stores most recent used sounds, tracks use history with MRU list.
class SoundCache final :
    public ResourceCache<String, std::shared_ptr<std::vector<uint8_t>>>
{
public:
    typedef std::shared_ptr<std::vector<uint8_t>> DataRef;

    SoundCache() : ResourceCache(DEFAULT_SOUNDCACHESIZE_KB)
    {
    }

private:
    // Calculates item size; expects to return 0 if an item is invalid
    // and should not be added to the cache.
    size_t CalcSize(const DataRef &item) override
    {
        assert(item);
        return item ? item->size() : 0u;
    }
};


// Maximal sound asset size which is allowed to be loaded at once;
// anything larger will be streamed
static size_t MaxLoadAtOnce = DEFAULT_SOUNDLOADATONCE_KB;
static SoundCache SndCache;

void soundcache_set_rules(size_t max_loadatonce, size_t max_cachesize)
{
    MaxLoadAtOnce = max_loadatonce;
    SndCache.SetMaxCacheSize(max_cachesize);
    Debug::Printf("Sound cache set: %zu KB", max_cachesize / 1024);
}

void soundcache_clear()
{
    SndCache.Clear();
}

void soundcache_precache(const AssetPath &apath)
{
    if (SndCache.GetMaxCacheSize() == 0)
        return; // cache is disabled
    if (SndCache.Exists(apath.Name))
        return; // already in cache
    auto s_in = AssetMgr->OpenAsset(apath);
    if (!s_in)
        return; // failed to open asset
    size_t asset_size = static_cast<size_t>(s_in->GetLength());
    if (asset_size > MaxLoadAtOnce)
        return; // too big for the cache
    // Read and put into the cache
    auto sounddata = std::make_shared<std::vector<uint8_t>>(asset_size);
    s_in->Read(sounddata->data(), asset_size);
    SndCache.Put(apath.Name, sounddata);
}

std::unique_ptr<SoundClip> load_sound_clip(const AssetPath &apath, const char *extension_hint, bool loop)
{
    size_t asset_size;
    std::unique_ptr<Stream> s_in;
    auto sounddata = SndCache.Get(apath.Name);
    if (sounddata)
    {
        asset_size = sounddata->size();
    }
    else
    {
        s_in = AssetMgr->OpenAsset(apath);
        if (!s_in)
            return nullptr;
        asset_size = static_cast<size_t>(s_in->GetLength());
    }

    const auto asset_ext = AGS::Common::Path::GetFileExtension(apath.Name);
    const auto ext_hint = asset_ext.IsEmpty() ? String(extension_hint) : asset_ext;

    int slot{};
    // If sound data was cached, or asset's size is small enough to load at once,
    // then load/use it and update the cache if necessary
    if (sounddata || asset_size <= MaxLoadAtOnce)
    {
        if (!sounddata)
        {
            sounddata.reset(new std::vector<uint8_t>(asset_size));
            s_in->Read(sounddata->data(), asset_size);
            SndCache.Put(apath.Name, sounddata);
        }
        slot = audio_core_slot_init(sounddata, ext_hint, loop);
    }
    // Otherwise, if asset's size is too large, start streaming
    else
    {
        slot = audio_core_slot_init(std::move(s_in), ext_hint, loop);
    }

    if (slot < 0) { return nullptr; }

    const auto sound_type = ScriptAudioClip::GetAudioFileTypeFromExt(ext_hint.GetCStr());
    return std::unique_ptr<SoundClip>(new SoundClip(slot, sound_type, loop));
}

void stop_all_sound_and_music() 
{
    stop_voice_nonblocking();
    // This will also clear the queues
    gameaudio.RemoveAllPlaybacks();
}

void shutdown_sound() 
{
    stop_all_sound_and_music(); // game logic
    audio_core_shutdown(); // audio core system
    soundcache_clear(); // clear cached data
    sys_audio_shutdown(); // backend; NOTE: sys_main will know if it's required
    usetup.AudioEnabled = false;
}
