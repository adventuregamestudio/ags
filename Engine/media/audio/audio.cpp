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

//
// Sound playbacks and channels management.
//
// AudioPlaybackPool is used to store all playbacks, both active and queued.
// Their order is arbitrary and does not matter for the game logic nor script.
typedef IndexedObjectPool<std::shared_ptr<SoundClip>, int32_t, -1> AudioPlaybackPool;
static AudioPlaybackPool _playbacks;
static std::array<std::shared_ptr<SoundClip>, TOTAL_AUDIO_CHANNELS> _channels;
static std::array<int, TOTAL_AUDIO_CHANNELS> _chanIDToPlaybackID;
// PlaybackRef helper struct maps the playback to the channel id and indexes in active lists;
// not created for playbacks saved in queue
struct PlaybackRef
{
    int ChannelID = -1; // index in channels
    int ActiveOrder = -1; // index in active plays
    int ActiveOrderPerType = -1; // index in active plays per their type

    PlaybackRef() = default;
    PlaybackRef(int chan_id, int active_order, int active_type_order)
        : ChannelID(chan_id), ActiveOrder(active_order), ActiveOrderPerType(active_type_order) {}
};
static std::unordered_map<int, PlaybackRef> _playbackIDToRef;
// Active playbacks are the ones that are currently playing (placed on channels).
// They are stored in the order they started, and used for exporting this list to script.
// TODO: consider also keeping fading-out playbacks here. Currently they are split out,
// and detached from script. If we decide to keep these exposed, we will need some kind
// of a indicator for them, such as a "state" or "role" property that would let users know
// that they are about to be removed by crossfade mechanic.
static std::vector<std::shared_ptr<SoundClip>> _activePlays;
static std::vector<std::vector<std::shared_ptr<SoundClip>>> _activePlaysPerType;
// Queued playbacks (use vector, because they may be started or removed from the middle too).
static std::vector<std::shared_ptr<SoundClip>> _audioQueue;
std::unordered_map<int, CrossfadeState> _crossfades;


std::shared_ptr<SoundClip> AudioPlays::AddPlayback(std::unique_ptr<SoundClip> &&clip, int playback_id)
{
    std::shared_ptr<SoundClip> clip_shptr(clip.release());
    if (playback_id < 0)
        playback_id = _playbacks.Add(clip_shptr);
    else
        _playbacks.Set(clip_shptr, playback_id);
    clip_shptr->SetPlaybackID(playback_id);
    return clip_shptr;
}

static bool IsPlaybackActive(int playback_id)
{
    return _playbackIDToRef.count(playback_id) > 0;
}

// Make playback active and place it on a channel
static void SetPlaybackToChannel(std::shared_ptr<SoundClip> &clip, int chan_id)
{
    int active_play_order = _activePlays.size();
    int active_type_order = -1;
    _activePlays.push_back(clip);
    int type_id = clip->GetSourceAudioType();
    if (type_id >= 0 && static_cast<uint32_t>(type_id) < _activePlaysPerType.size())
    {
        active_type_order = _activePlaysPerType[type_id].size();
        _activePlaysPerType[type_id].push_back(clip);
    }
    _playbackIDToRef[clip->GetAudioPlaybackID()] = PlaybackRef(chan_id, active_play_order, active_type_order);
    AudioChans::SetToChannel(chan_id, clip);
}

// Remove playback from active playbacks or queue; still keeps it in the playbacks pool
static void RemovePlaybackActivesAndQueue(int playback_id)
{
    if (IsPlaybackActive(playback_id))
    {
        auto &play_ref = _playbackIDToRef[playback_id];
        if (play_ref.ChannelID >= 0 && static_cast<uint32_t>(play_ref.ChannelID) < _channels.size())
        {
            _channels[play_ref.ChannelID] = nullptr;
            _chanIDToPlaybackID[play_ref.ChannelID] = -1;
            _activePlays.erase(_activePlays.begin() + play_ref.ActiveOrder);
            int type_id = _playbacks[playback_id]->GetSourceAudioType();
            if (type_id >= 0 && static_cast<uint32_t>(type_id) < _activePlaysPerType.size())
            {
                auto &playbacks = _activePlaysPerType[type_id];
                playbacks.erase(playbacks.begin() + play_ref.ActiveOrderPerType);
            }

            for (auto &ref : _playbackIDToRef)
            {
                if (ref.second.ActiveOrder > play_ref.ActiveOrder)
                    ref.second.ActiveOrder--;
                if (ref.second.ActiveOrderPerType > play_ref.ActiveOrderPerType)
                    ref.second.ActiveOrderPerType--;
            }

            play_ref = {};
        }
    }
    else
    {
        auto it_queue = std::find(_audioQueue.begin(), _audioQueue.end(), _playbacks[playback_id]);
        if (it_queue != _audioQueue.end())
            _audioQueue.erase(it_queue);
    }

    // Detach and invalidate the script object, if one exists.
    // This is done because the playback is no longer in the active or scheduled state,
    // and we do not want user script to have an access to it anymore.
    _playbacks[playback_id]->SetScriptHandle(0);
}

std::shared_ptr<SoundClip> AudioPlays::AddPlaybackToChannel(std::unique_ptr<SoundClip> &&clip, int chan_id, int playback_id)
{
    auto clip_shptr = AddPlayback(std::move(clip), playback_id);
    SetPlaybackToChannel(clip_shptr, chan_id);
    return clip_shptr;
}

std::shared_ptr<SoundClip> AudioPlays::AddPlaybackToQueue(std::unique_ptr<SoundClip> &&clip, int playback_id)
{
    auto clip_shptr = AddPlayback(std::move(clip), playback_id);
    _audioQueue.push_back(clip_shptr);
    return clip_shptr;
}

std::shared_ptr<SoundClip> AudioPlays::GetPlayback(int playback_id)
{
    return _playbacks.IsInUse(playback_id) ? _playbacks[playback_id] : nullptr;
}

const std::vector<std::shared_ptr<SoundClip>> &AudioPlays::GetActivePlays()
{
    return _activePlays;
}

const std::vector<std::shared_ptr<SoundClip>> &AudioPlays::GetActivePlaysForType(int type_id)
{
    if (type_id >= 0 && static_cast<uint32_t>(type_id) < _activePlaysPerType.size())
        return _activePlaysPerType[type_id];
    return _activePlays;
}

const std::vector<std::shared_ptr<SoundClip>> &AudioPlays::GetQueue()
{
    return _audioQueue;
}

const std::unordered_map<int, CrossfadeState> &AudioPlays::GetCrossfades()
{
    return _crossfades;
}

void AudioPlays::MoveQueuedPlaybackToChannel(size_t queue_index, int chan_id)
{
    if (queue_index >= 0 && queue_index < _audioQueue.size())
    {
        auto clip = _audioQueue[queue_index];
        _audioQueue.erase(_audioQueue.begin() + queue_index);
        if (clip->Play())
        {
            SetPlaybackToChannel(clip, chan_id);
        }
    }
}

void AudioPlays::StartCrossfadeIn(int playback_id, int target_volume, int step)
{
    // Only start crossfade-in if it is already active and on channel
    if (IsPlaybackActive(playback_id))
    {
        auto aplay = _playbacks[playback_id];
        aplay->SetVolume(0); // always begin with zero volume
        _crossfades[playback_id] = CrossfadeState(aplay, target_volume, step);
    }
}

void AudioPlays::StartCrossfadeOut(int playback_id, int step, bool remove_if_inactive)
{
    if (!remove_if_inactive || IsPlaybackActive(playback_id))
    {
        RemovePlaybackActivesAndQueue(playback_id);
        _crossfades[playback_id] = CrossfadeState(_playbacks[playback_id], 0, -step);
    }
    else
    {
        // If it turned out that the clip was not active, then simply remove it at once
        RemovePlayback(playback_id);
    }
}

void AudioPlays::RemovePlayback(int playback_id)
{
    if (_playbacks.IsInUse(playback_id))
    {
        RemovePlaybackActivesAndQueue(playback_id);
        _crossfades.erase(playback_id);
        _playbackIDToRef.erase(playback_id);
        _playbacks.Free(playback_id);
    }
}

void AudioPlays::RemoveAllPlaybacks()
{
    _playbacks.Clear();
    for (auto &chan : _channels)
        chan = {};
    for (auto &id : _chanIDToPlaybackID)
        id = -1;
    _playbackIDToRef.clear();
    _activePlays.clear();
    _activePlaysPerType.clear();
    _audioQueue.clear();
    _crossfades.clear();
}

ScriptAudioPlayback *AudioPlays::CreateEmptyScriptPlayback()
{
    ScriptAudioPlayback *sc_aplay = new ScriptAudioPlayback();
    ccRegisterManagedObject(sc_aplay, sc_aplay);
    return sc_aplay;
}

std::shared_ptr<SoundClip> AudioChans::GetAtChannel(int index)
{
    return (index >= 0 && static_cast<uint32_t>(index) < _channels.size()) ? _channels[index] : nullptr;
}

std::shared_ptr<SoundClip> AudioChans::GetAtChannelIfPlaying(int index)
{
    auto clip = GetAtChannel(index);
    return (clip != nullptr && clip->IsReady()) ? clip : nullptr;
}

int AudioChans::GetPlaybackIDFromChan(int index)
{
    return (index >= 0 && static_cast<uint32_t>(index) < _channels.size()) ?
        _chanIDToPlaybackID[index] : -1;
}

int AudioChans::GetChannelIDFromPlayback(int index)
{
    return (_playbackIDToRef.count(index) > 0) ?
        _playbackIDToRef[index].ChannelID : -1;
}

static void SetClipOnChannel(int index, std::shared_ptr<SoundClip> &clip)
{
    if ((clip != nullptr) && (_channels[index]))
        Debug::Printf(kDbgMsg_Warn, "WARNING: channel %d - clip overwritten", index);

    _channels[index] = clip;
    _playbackIDToRef[clip->GetAudioPlaybackID()].ChannelID = index;
    _chanIDToPlaybackID[index] = clip->GetAudioPlaybackID();
}

void AudioChans::SetToChannel(int index, std::shared_ptr<SoundClip> &clip)
{
    SetClipOnChannel(index, clip);
}

std::shared_ptr<SoundClip> AudioChans::MoveChannel(int from, int to)
{
    auto clip = _channels[from];
    _channels[from].reset();
    SetClipOnChannel(to, clip);
    return clip;
}

void AudioChans::DeleteClipOnChannel(int index)
{
    if (_channels[index])
    {
        AudioPlays::RemovePlayback(_channels[index]->GetAudioPlaybackID());
        _channels[index].reset();
    }
}

extern GameSetupStruct game;
extern RoomStruct thisroom;
extern CharacterInfo*playerchar;
extern CCAudioChannel ccDynamicAudioChannel;

extern volatile int switching_away_from_game;
extern int frames_per_second; // for queue "hack"

std::vector<ScriptAudioType> scrAudioTypes;
ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];

void init_game_audio(const GameSetupStruct &game)
{
    _chanIDToPlaybackID.fill(-1);
    _activePlaysPerType.resize(game.audioClipTypes.size());
}

void start_or_fade_in_clip(int chan_id)
{
    if (AudioChans::ChannelHasClip(chan_id))
    {
        auto soundfx = AudioChans::GetAtChannel(chan_id);
        int atype = soundfx->GetSourceAudioType();
        if (atype > 0 && static_cast<uint32_t>(atype) < game.audioClipTypes.size())
        {
            int cf_step = game.audioClipTypes[atype].CrossfadeSpeed;
            if (cf_step > 0)
                AudioPlays::StartCrossfadeIn(soundfx->GetAudioPlaybackID(), soundfx->GetVolume(), cf_step);
        }
    }
}

void stop_or_fade_out_channel(int chan_id)
{
    if (AudioChans::ChannelHasClip(chan_id))
    {
        auto old_soundfx = AudioChans::GetAtChannel(chan_id);
        int atype = old_soundfx->GetSourceAudioType();
        if (atype > 0 && static_cast<uint32_t>(atype) < game.audioClipTypes.size())
        {
            int cf_step = game.audioClipTypes[old_soundfx->GetSourceAudioType()].CrossfadeSpeed;
            // Don't crossfade if skipping a cutscene
            if ((play.fast_forward == 0) && (cf_step > 0))
            {
                AudioPlays::StartCrossfadeOut(old_soundfx->GetAudioPlaybackID(), cf_step, true);
                return;
            }
        }

        // If crossfade was not started, then simply remove this playback and free the channel
        AudioPlays::RemovePlayback(old_soundfx->GetAudioPlaybackID());
    }
}

// Finds a suitable audio channel to play on. This might be a free channel,
// or an occupied channel which playback could be replaced
static int find_audio_channel_for_play(const AudioPlaySetup &aplay, int priority, bool interruptEqualPriority,
    bool for_queue)
{
    if (!interruptEqualPriority)
        priority--;

    int start_chan = game.GetFirstGenericAudioChannel();
    int end_chan = game.GetAudioChannelCount();
    int min_priority = INT32_MAX;
    int min_play_order = INT32_MAX;
    int priority_chan = -1;

    // If this type have reached the limit of its max playbacks,
    // then we must replace at least one of its own playbacks
    const bool replace_same_type = !for_queue
        && ((game.audioClipTypes[aplay.AudioType].MaxPlaybacks > 0)
        && static_cast<uint32_t>(game.audioClipTypes[aplay.AudioType].MaxPlaybacks) <= AudioPlays::GetActivePlaysForType(aplay.AudioType).size());

    if (game.audioClipTypes[aplay.AudioType].ReservedChannels > 0)
    {
        start_chan = 0;
        for (int i = 0; i < aplay.AudioType; i++)
        {
            start_chan += game.audioClipTypes[i].ReservedChannels;
        }
        end_chan = std::min(game.GetAudioChannelCount(),
            start_chan + game.audioClipTypes[aplay.AudioType].ReservedChannels);
    }

    for (int i = start_chan; i < end_chan; i++)
    {
        auto ch = AudioChans::GetAtChannelIfPlaying(i);
        // Found empty channel
        if (!ch)
        {
            // If we are requested to replace a playback of the same type, then we
            // ignore empty channel and continue searching
            if (replace_same_type)
                continue;
            return i;
        }

        const bool can_replace = !replace_same_type || (ch->GetSourceAudioType() == aplay.AudioType);
        const auto &play_ref = _playbackIDToRef[ch->GetAudioPlaybackID()];
        // Choose this channel if it has lower or equal priority than the new playback;
        // try to select a channel which playback has the lowest priority and lowest play order
        if (can_replace && (ch->GetPriority() <= priority) &&
            ((ch->GetPriority() < min_priority) || (ch->GetPriority() == min_priority) && (play_ref.ActiveOrder < min_play_order)))
        {
            min_priority = ch->GetPriority();
            min_play_order = play_ref.ActiveOrder;
            priority_chan = i;
        }
        else if (can_replace && for_queue)
        {
            // When looking to place a queued clip, also check if any clip have *almost* finished.
            // In this case do replace this clip regardless of priority.
            // Try to start queued sounds 1 frame earlier, since having a new audio core (3.6.0 onwards),
            // the audio timing changed a little, and queued sounds have to start bit earlier
            // if we want them to sound seamless with the previous clips.
            // TODO: investigate better solutions? may require reimplementation of the sound queue.
            const float trigger_pos = (1000.f / frames_per_second) * 1.f;
            if ((ch->GetPosMs() >= (ch->GetLengthMs() - trigger_pos))
                && (play_ref.ActiveOrder < min_play_order))
            {
                min_priority = ch->GetPriority();
                min_play_order = play_ref.ActiveOrder;
                priority_chan = i;
            }
        }
    }

    return priority_chan;
}

bool is_audiotype_allowed_to_play(AudioFileType /*type*/)
{ // TODO: this is a remnant of an old audio logic, think this function over
    return usetup.AudioEnabled;
}

std::unique_ptr<SoundClip> load_sound_clip(const AudioPlaySetup &aplay, bool repeat)
{
    const ScriptAudioClip *audioClip = aplay.Clip;
    if (!is_audiotype_allowed_to_play((AudioFileType)audioClip->fileType))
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

static std::shared_ptr<SoundClip> queue_audio_clip_to_play(const AudioPlaySetup &aplay, int priority, int repeat, int fromOffset)
{
    auto soundfx = load_sound_clip(aplay, (repeat != 0));
    if (soundfx)
    {
        soundfx->SetPriority(priority);
        soundfx->Seek(fromOffset);
        return AudioPlays::AddPlaybackToQueue(std::move(soundfx));
    }
    else
    {
        debug_script_warn("Can't queue playback: failed to load clip %s", aplay.Clip->scriptName.GetCStr());
        return nullptr;
    }
}

// Various volume adjustments done right before SoundClip is set onto the channel
static void adjust_volume_before_play(SoundClip *soundfx)
{
    // Mute the audio clip if fast-forwarding the cutscene
    if (play.fast_forward) 
    {
        soundfx->SetMute(true);

        // FIXME!!
        // [IKM] According to the 3.2.1 logic the clip will restore
        // its value after cutscene, but only if originalVolAsPercentage
        // is not zeroed. Something I am not sure about: why does it
        // disable the clip under condition that there's more than one
        // channel for this audio type? It does not even check if
        // anything of this type is currently playing.
        if ((soundfx->GetSourceAudioType() != AUDIOTYPE_UNDEFINED)
            && (game.audioClipTypes[soundfx->GetSourceAudioType()].ReservedChannels != 1))
        {
            soundfx->SetVolume(0);
        }
    }

    // Apply dynamic audio type's volume
    // CHECKME: there is a confusing logic in sound clip classes, that they do not use
    // any modifiers when begin playing, therefore we must apply this only after
    // playback was started.
    if (!play.fast_forward)
        soundfx->SetVolumeFactor(play.dynamic_audio_type_volumes[soundfx->GetSourceAudioType()]);
}

static void audio_update_polled_stuff()
{
    ///////////////////////////////////////////////////////////////////////////
    // Do crossfades
    std::vector<int> rem_crossfades;
    for (auto &cf_item : _crossfades)
    {
        // There are two kinds of crossfade elements:
        // one that increases volume from 0 to target, and one that reduces it to 0
        auto &cf = cf_item.second;
        if (cf.VolumeStep > 0)
        {
            int new_vol = std::min(cf.TargetVolume, cf.Playback->GetVolume() + cf.VolumeStep);
            cf.Playback->SetVolume(new_vol);
            if (new_vol == cf.TargetVolume)
                rem_crossfades.push_back(cf_item.first);
        }
        else if (cf.VolumeStep < 0)
        {
            int new_vol = std::max(0, cf.Playback->GetVolume() + cf.VolumeStep);
            cf.Playback->SetVolume(new_vol);
            if (new_vol == 0)
                rem_crossfades.push_back(cf_item.first);
        }
    }
    for (auto playback_id : rem_crossfades)
    {
        if (_crossfades[playback_id].TargetVolume == 0)
            AudioPlays::RemovePlayback(playback_id);
        else
            _crossfades.erase(playback_id);
    }

    ///////////////////////////////////////////////////////////////////////////
    // Do audio queue
    const auto &audio_queue = AudioPlays::GetQueue();
    if (!audio_queue.empty())
    {
        for (size_t i = 0; i < audio_queue.size(); ++i)
        {
            const ScriptAudioClip *clip = &game.audioClips[audio_queue[i]->GetSourceClipID()];
            int channel = find_audio_channel_for_play(AudioPlaySetup(clip), clip->defaultPriority, false, true);
            if (channel >= 0)
            {
                // In case of starting a queued playback we dont crossfade-out the previous clip;
                // currently the queue logic replaces the clip only after the previous one ends.
                AudioChans::DeleteClipOnChannel(channel);
                adjust_volume_before_play(audio_queue[i].get());
                AudioPlays::MoveQueuedPlaybackToChannel(i, channel);
                // Optionally start crossfade for new clip
                start_or_fade_in_clip(channel);
            }
        }
    }

    ///////////////////////////////////////////////////////////////////////////
    // Do non-blocking voice speech
    // NOTE: there's only one speech channel, therefore it's either blocking
    // or non-blocking at any given time. If it's changed, we'd need to keep
    // record of every channel, or keep a count of active channels.
    if (play.IsNonBlockingVoiceSpeech())
    {
        if (!AudioChans::ChannelIsPlaying(SCHAN_SPEECH))
        {
            stop_voice_nonblocking();
        }
    }
}

std::shared_ptr<SoundClip> play_audio_clip_direct(const ScriptAudioClip *clip, int channel, int priority, bool repeat, int fromOffset, std::unique_ptr<SoundClip> &&soundfx)
{
    return play_audio_clip_direct(AudioPlaySetup(clip, clip ? clip->type : AUDIOTYPE_UNDEFINED, channel), priority, repeat, fromOffset, std::move(soundfx));
}

std::shared_ptr<SoundClip> play_audio_clip_direct(const AudioPlaySetup &aplay, int priority, bool repeat, int fromOffset, std::unique_ptr<SoundClip> &&soundfx)
{
    // This is either a AudioClip, or externally loaded sound
    assert(aplay.Clip || soundfx);
    assert((aplay.AudioType != AUDIOTYPE_UNDEFINED) || soundfx);

    if ((soundfx == nullptr) && aplay.Clip)
    {
        soundfx = load_sound_clip(aplay, (repeat) ? true : false);
    }
    if (soundfx == nullptr)
    {
        debug_script_log("AudioClip.Play: unable to load sound file");
        return nullptr;
    }

    if (!soundfx->PlayFrom(fromOffset))
    {
        debug_script_log("AudioClip.Play: failed to play sound file");
        return nullptr;
    }

    soundfx->SetPriority(priority);
    adjust_volume_before_play(soundfx.get());
    // There's a special case in this function, where we do not have a specified channel.
    // In practice this is currently used when restoring a fading-out playback.
    if (aplay.AudioChannel >= 0)
        return AudioPlays::AddPlaybackToChannel(std::move(soundfx), aplay.AudioChannel, aplay.AudioPlaybackID);
    else
        return AudioPlays::AddPlayback(std::move(soundfx), aplay.AudioPlaybackID);
}

void remove_clips_of_type_from_queue(int audioType) 
{
    for (size_t i = 0; i < _audioQueue.size();)
    {
        auto soundfx = _audioQueue[i];
        if ((audioType == SCR_NO_VALUE) || (soundfx->GetSourceAudioType() == audioType))
        {
            AudioPlays::RemovePlayback(soundfx->GetAudioPlaybackID());
        }
        else
        {
            i++;
        }
    }
}

std::shared_ptr<SoundClip> play_audio_clip(const AudioPlaySetup &aplay, int priority, int repeat, int fromOffset, bool queueIfNoChannel)
{
    assert(aplay.Clip);
    assert(aplay.AudioType != AUDIOTYPE_UNDEFINED);

    const ScriptAudioClip *clip = aplay.Clip;

    if (!queueIfNoChannel)
        remove_clips_of_type_from_queue(aplay.AudioType);

    if (priority == SCR_NO_VALUE)
        priority = clip->defaultPriority;
    if (repeat == SCR_NO_VALUE)
        repeat = clip->defaultRepeat;

    int channel = aplay.AudioChannel;
    if (channel < 0)
        channel = find_audio_channel_for_play(aplay, priority, !queueIfNoChannel, queueIfNoChannel);
    if (channel < 0)
    {
        if (queueIfNoChannel)
            return queue_audio_clip_to_play(aplay, priority, repeat, fromOffset);
        
        debug_script_log("AudioClip.Play: no channels available to interrupt PRI:%d TYPE:%d", priority, aplay.AudioType);
        return nullptr;
    }

    // Remove old clip (if there's one on this channel), or crossfade it out
    stop_or_fade_out_channel(channel);
    // Start the new sound
    auto soundfx = play_audio_clip_direct(AudioPlaySetup(aplay.Clip, aplay.AudioType, channel, aplay.AudioPlaybackID), priority, repeat != 0, fromOffset);
    // Optionally do crossfade-in for the new clip (if it's run)
    if (soundfx)
        start_or_fade_in_clip(channel);
    return soundfx;
}

std::shared_ptr<SoundClip> play_audio_clip(const ScriptAudioClip *clip, int priority, int repeat, int fromOffset, bool queueIfNoChannel)
{
    return play_audio_clip(AudioPlaySetup(clip, clip->type), priority, repeat, fromOffset, queueIfNoChannel);
}

std::shared_ptr<SoundClip> play_audio_clip_by_index(int audioClipIndex)
{
    if ((audioClipIndex >= 0) && ((size_t)audioClipIndex < game.audioClips.size()))
        return play_audio_clip(&game.audioClips[audioClipIndex], SCR_NO_VALUE, SCR_NO_VALUE);
    else 
        return nullptr;
}

void stop_and_destroy_channel(int chid)
{
    if ((chid < 0) || (chid >= TOTAL_AUDIO_CHANNELS))
        quit("!StopChannel: invalid channel ID");

    AudioChans::DeleteClipOnChannel(chid);
}



int get_volume_factor_for_distance(int emitter_x, int emitter_y, int max_dist)
{
    int distx = playerchar->x - emitter_x;
    int disty = playerchar->y - emitter_y;
    int dist = (int)::sqrt((double)(distx*distx + disty*disty));
    dist = std::min(dist, max_dist);

    // if they're quite close, full volume
    int factor = 100;
    if (dist >= AMBIENCE_FULL_DIST)
    {
        // else get the relative volume factor
        factor = (max_dist - (dist - AMBIENCE_FULL_DIST)) * 100 / max_dist;
    }
    return factor;
}

void update_directional_sound_vol()
{
    for (int chnum = NUM_SPEECH_CHANS; chnum < game.GetAudioChannelCount(); chnum++)
    {
        auto ch = AudioChans::GetAtChannelIfPlaying(chnum);
        if ((ch != nullptr) && (ch->GetEmitterPosition().X >= 0)) 
        {
            ch->ApplyDirectionalModifier(
                get_volume_factor_for_distance(
                    ch->GetEmitterPosition().X,
                    ch->GetEmitterPosition().Y,
                    ch->GetEmitterMaxDistance()));
        }
    }
}

void stop_all_sound_and_music() 
{
    stop_voice_nonblocking();
    for (int i = 0; i < TOTAL_AUDIO_CHANNELS; ++i)
        stop_and_destroy_channel(i);
    // This will also clear the queues
    AudioPlays::RemoveAllPlaybacks();
}

void shutdown_sound() 
{
    stop_all_sound_and_music(); // game logic
    audio_core_shutdown(); // audio core system
    soundcache_clear(); // clear cached data
    sys_audio_shutdown(); // backend; NOTE: sys_main will know if it's required
    usetup.AudioEnabled = false;
}


//=============================================================================
// Music update is scheduled when the voice speech stops;
// we do a small delay before reverting any volume adjustments
static bool music_update_scheduled = false;
static auto music_update_at = Clock::now();

void cancel_scheduled_music_update() {
    music_update_scheduled = false;
}

void schedule_music_update_at(Clock::time_point at) {
    music_update_scheduled = true;
    music_update_at = at;
}

void postpone_scheduled_music_update_by(std::chrono::milliseconds duration) {
    if (!music_update_scheduled) { return; }
    music_update_at += duration;
}

void process_scheduled_music_update() {
    if (!music_update_scheduled) { return; }
    if (music_update_at > Clock::now()) { return; }
    cancel_scheduled_music_update();
    apply_volume_drop_modifier(AUDIOTYPE_UNDEFINED, false);
}
// end scheduled music update functions
//=============================================================================

// add/remove the volume drop to the audio channels while speech is playing
void apply_volume_drop_modifier(int audio_type, bool apply_drop)
{
    if (audio_type == AUDIOTYPE_UNDEFINED)
    {
        for (uint32_t i = 0; i < game.audioClipTypes.size(); ++i)
        {
            play.dynamic_audio_type_volumes[i] = apply_drop
                ? game.audioClipTypes[i].Volume * game.audioClipTypes[i].SpeechVolumeFactor / 100
                : game.audioClipTypes[i].Volume;
        }
    }
    else
    {
        play.dynamic_audio_type_volumes[audio_type] = apply_drop
            ? game.audioClipTypes[audio_type].Volume * game.audioClipTypes[audio_type].SpeechVolumeFactor / 100
            : game.audioClipTypes[audio_type].Volume;
    }
    

    // Update all active playbacks
    update_audio_playback_volume(audio_type);
}

// Checks if speech voice-over is currently playing, and reapply volume drop to all other active clips
void update_volume_drop_if_voiceover(int audio_type)
{
    apply_volume_drop_modifier(audio_type, play.speech_has_voice);
}

void update_audio_playback_volume(int type)
{
    for (int i = NUM_SPEECH_CHANS; i < game.GetAudioChannelCount(); i++)
    {
        auto ch = AudioChans::GetAtChannelIfPlaying(i);
        if (ch && ch->GetSourceClipID() >= 0)
        {
            if ((type == AUDIOTYPE_UNDEFINED) || (ch->GetSourceAudioType() == type))
                ch->SetVolumeFactor(play.dynamic_audio_type_volumes[ch->GetSourceAudioType()]);
        }
    }
}

void update_audio_queue_volume(int audio_type)
{
    for (auto &soundfx : _audioQueue)
    {
        if ((audio_type == AUDIOTYPE_UNDEFINED) || (soundfx->GetSourceAudioType() == audio_type))
            soundfx->SetVolumeFactor(play.dynamic_audio_type_volumes[soundfx->GetSourceAudioType()]);
    }
}

// Sync logical game channels with the audio backend:
// startup new assigned clips, apply changed parameters.
void sync_audio_playback()
{
    // Update the active playbacks and dispose the finished / invalid ones
    std::vector<int> rem_plays;
    for (const auto &play : _activePlays)
    {
        if (!play->Update())
        {
            rem_plays.push_back(play->GetAudioPlaybackID());
        }
    }
    // Update fading-out playbacks only, because they are removed from _activePlays
    for (const auto &cf : _crossfades)
    {
        if ((cf.second.TargetVolume == 0) && !cf.second.Playback->Update())
        {
            rem_plays.push_back(cf.second.Playback->GetAudioPlaybackID());
        }
    }
    // Remove playbacks that stopped or otherwise failed during update
    for (const auto &rem : rem_plays)
    {
        AudioPlays::RemovePlayback(rem);
    }
}

// Update the music, and advance the crossfade on a step
// (this should only be called once per game loop)
void update_audio_system_on_game_loop ()
{
    update_polled_stuff();

    // Sync logical game channels with the audio backend
    // NOTE: we update twice, first time here - because we need to know
    // which clips are still playing before updating the sound transitions
    // and queues, then second time later - because we need to apply any
    // changes to channels / parameters.
    // TODO: investigate options for optimizing this.
    sync_audio_playback();

    process_scheduled_music_update();

    audio_update_polled_stuff();

    if (get_loop_counter() % 5 == 0) // TODO: investigate why we do this each 5 frames?
    {
        update_directional_sound_vol();
    }

    // Sync logical game channels with the audio backend again
    sync_audio_playback();
}
