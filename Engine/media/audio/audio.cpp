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
#include <stdio.h>
#include <math.h>
#include "platform/platform.h"
#include "media/audio/audio.h"
#include "ac/audiocliptype.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/audiochannel.h"
#include "ac/audioclip.h"
#include "ac/game.h"
#include "ac/gamesetup.h"
#include "ac/path_helper.h"
#include "ac/view.h"
#include "ac/dynobj/cc_dynamicobjectref.h"
#include "ac/dynobj/dynobj_manager.h"
#include "ac/dynobj/scriptaudioplayback.h"
#include "media/audio/sound.h"
#include "debug/debug_log.h"
#include "debug/debugger.h"
#include "ac/common.h"
#include "ac/file.h"
#include "ac/global_audio.h"
#include "util/stream.h"
#include "data/assetmanager.h"
#include "ac/timer.h"
#include "main/game_run.h"
#include "media/audio/audio_core.h"
#include "platform/base/sys_main.h"
#include "script/script_runtime.h"
#include "util/indexedobjectpool.h"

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
