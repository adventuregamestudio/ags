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
typedef IndexedObjectPool<std::shared_ptr<SoundClip>, int32_t, -1> AudioPlaybackPool;
static AudioPlaybackPool _playbacks;
static std::array<std::shared_ptr<SoundClip>, TOTAL_AUDIO_CHANNELS> _channels;
static std::array<int, TOTAL_AUDIO_CHANNELS> _chanIDToPlaybackID;
static std::unordered_map<int, int> _playbackIDToChanID;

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

std::shared_ptr<SoundClip> AudioPlays::AddPlaybackToChannel(std::unique_ptr<SoundClip> &&clip, int chan_id, int playback_id)
{
    auto clip_shptr = AddPlayback(std::move(clip), playback_id);
    AudioChans::SetToChannel(chan_id, clip_shptr);
    return clip_shptr;
}

std::shared_ptr<SoundClip> AudioPlays::GetPlayback(int playback_id)
{
    return _playbacks.IsInUse(playback_id) ? _playbacks[playback_id] : nullptr;
}

void AudioPlays::RemovePlayback(int playback_id)
{
    if (_playbacks.IsInUse(playback_id))
    {
        int chan_id = _playbackIDToChanID[playback_id];
        if (chan_id >= 0 && static_cast<uint32_t>(chan_id) < _channels.size())
        {
            _channels[chan_id] = nullptr;
            _chanIDToPlaybackID[chan_id] = -1;
        }
        _playbackIDToChanID.erase(playback_id);
        _playbacks.Free(playback_id);
    }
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
    return (_playbackIDToChanID.count(index) > 0) ?
        _playbackIDToChanID[index] : -1;
}

static void SetClipOnChannel(int index, std::shared_ptr<SoundClip> &clip)
{
    if ((clip != nullptr) && (_channels[index]))
        Debug::Printf(kDbgMsg_Warn, "WARNING: channel %d - clip overwritten", index);

    _channels[index] = clip;
    _playbackIDToChanID[clip->GetAudioPlaybackID()] = index;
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
extern CCAudioChannel ccDynamicAudio;

extern volatile int switching_away_from_game;
extern int frames_per_second; // for queue "hack"

ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];
int reserved_channel_count = 0;

void calculate_reserved_channel_count()
{
    int reservedChannels = 0;
    for (size_t i = 0; i < game.audioClipTypes.size(); i++)
    {
        reservedChannels += game.audioClipTypes[i].reservedChannels;
    }
    reserved_channel_count = reservedChannels;
}

void init_game_audio()
{
    _chanIDToPlaybackID.fill(-1);
}

int get_playback_start_volume(const AudioPlaySetup &aplay)
{
    // Accoring to the existing rules, audio type's volume, if set at runtime,
    // will override the clip's own default volume.
    if (play.default_audio_type_volumes[aplay.AudioType] >= 0)
        return play.default_audio_type_volumes[aplay.AudioType];

    return aplay.Clip->defaultVolume;
}

void start_fading_in_new_track_if_applicable(int fadeInChannel, const AudioPlaySetup &newSound)
{
    int crossfadeSpeed = game.audioClipTypes[newSound.AudioType].crossfadeSpeed;
    if (crossfadeSpeed > 0)
    {
        play.crossfade_in_volume_per_step = crossfadeSpeed;
        play.crossfade_final_volume_in = get_playback_start_volume(newSound);
        play.crossfading_in_channel = fadeInChannel;
    }
}

static void move_track_to_crossfade_channel(int currentChannel, int crossfadeSpeed, int fadeInChannel, const AudioPlaySetup &newSound)
{
    stop_and_destroy_channel(SPECIAL_CROSSFADE_CHANNEL);
    auto cfade_clip = AudioChans::MoveChannel(currentChannel, SPECIAL_CROSSFADE_CHANNEL);
    if (!cfade_clip)
        return;

    play.crossfading_out_channel = SPECIAL_CROSSFADE_CHANNEL;
    play.crossfade_step = 0;
    play.crossfade_initial_volume_out = cfade_clip->GetVolume100();
    play.crossfade_out_volume_per_step = crossfadeSpeed;

    play.crossfading_in_channel = fadeInChannel;
    if (newSound.Clip)
    {
        start_fading_in_new_track_if_applicable(fadeInChannel, newSound);
    }
}

// NOTE: this function assumes one of the user channels
void stop_or_fade_out_channel(int fadeOutChannel, int fadeInChannel, const AudioPlaySetup &newSound)
{
    int play_atype = AudioChannel_GetPlayingType(&scrAudioChannel[fadeOutChannel]);
    if ((play.fast_forward == 0) && // don't crossfade if skipping a cutscene
        (play_atype >= 0) && (game.audioClipTypes[play_atype].crossfadeSpeed > 0))
    {
        move_track_to_crossfade_channel(fadeOutChannel, game.audioClipTypes[play_atype].crossfadeSpeed, fadeInChannel, newSound);
    }
    else
    {
        stop_and_destroy_channel(fadeOutChannel);
    }
}

static int find_free_audio_channel(const AudioPlaySetup &aplay, int priority, bool interruptEqualPriority,
    bool for_queue = true)
{
    int lowestPrioritySoFar = 9999999;
    int lowestPriorityID = -1;
    int channelToUse = -1;

    if (!interruptEqualPriority)
        priority--;

    int startAtChannel = reserved_channel_count;
    int endBeforeChannel = game.numGameChannels;

    if (game.audioClipTypes[aplay.AudioType].reservedChannels > 0)
    {
        startAtChannel = 0;
        for (int i = 0; i < aplay.AudioType; i++)
        {
            startAtChannel += game.audioClipTypes[i].reservedChannels;
        }
        // NOTE: we allow to place sound on a crossfade channel for backward compatibility,
        // but ONLY for the case of audio type with reserved channels (weird quirk).
        endBeforeChannel = std::min(game.numCompatGameChannels,
            startAtChannel + game.audioClipTypes[aplay.AudioType].reservedChannels);
    }

    for (int i = startAtChannel; i < endBeforeChannel; i++)
    {
        auto ch = AudioChans::GetAtChannelIfPlaying(i);
        if (ch == nullptr)
        {
            channelToUse = i;
            stop_and_destroy_channel(i);
            break;
        }
        if ((ch->GetPriority() < lowestPrioritySoFar) &&
            (ch->GetSourceAudioType() == aplay.AudioType))
        {
            lowestPrioritySoFar = ch->GetPriority();
            lowestPriorityID = i;
        }
        // NOTE: This is a "hack" for starting queued clips;
        // since having a new audio system (3.6.0 onwards), the audio timing
        // changed a little, and queued sounds have to start bit earlier
        // if we want them to sound seamless with the previous clips.
        // TODO: investigate better solutions? may require reimplementation of the sound queue.
        if (for_queue && (ch->GetSourceAudioType() == aplay.AudioType))
        { // try to start queued sounds 1 frame earlier
            const float trigger_pos = (1000.f / frames_per_second) * 1.f;
            if (ch->GetPosMs() >= (ch->GetLengthMs() - trigger_pos))
            {
                lowestPrioritySoFar = priority;
                lowestPriorityID = i;
            }
        }
    }

    if ((channelToUse < 0) && (lowestPriorityID >= 0) &&
        (lowestPrioritySoFar <= priority))
    {
        stop_or_fade_out_channel(lowestPriorityID, lowestPriorityID, aplay);
        channelToUse = lowestPriorityID;
    }
    else if ((channelToUse >= 0) && (play.crossfading_in_channel < 1))
    {
        start_fading_in_new_track_if_applicable(channelToUse, aplay);
    }
    return channelToUse;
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
        soundClip->SetVolume100(get_playback_start_volume(aplay));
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
        soundClip->SetVolume100(100);
    }
    return soundClip;
}

std::unique_ptr<SoundClip> load_sound_clip(const ScriptAudioClip *audioClip, bool repeat)
{
    return load_sound_clip(AudioPlaySetup(audioClip), repeat);
}

static void audio_update_polled_stuff()
{
    ///////////////////////////////////////////////////////////////////////////
    // Do crossfade
    play.crossfade_step++;

    if (play.crossfading_out_channel > 0 && !AudioChans::GetAtChannelIfPlaying(play.crossfading_out_channel))
        play.crossfading_out_channel = 0;

    if (play.crossfading_out_channel > 0)
    {
        auto ch = AudioChans::GetAtChannel(play.crossfading_out_channel);
        int newVolume = ch ? ch->GetVolume100() - play.crossfade_out_volume_per_step : 0;
        if (newVolume > 0)
        {
            ch->SetVolume100(newVolume);
        }
        else
        {
            stop_and_destroy_channel(play.crossfading_out_channel);
            play.crossfading_out_channel = 0;
        }
    }

    if (play.crossfading_in_channel > 0 && !AudioChans::GetAtChannelIfPlaying(play.crossfading_in_channel))
        play.crossfading_in_channel = 0;

    if (play.crossfading_in_channel > 0)
    {
        auto ch = AudioChans::GetAtChannel(play.crossfading_in_channel);
        int newVolume = ch ? ch->GetVolume100() + play.crossfade_in_volume_per_step : 0;
        if (newVolume > play.crossfade_final_volume_in)
        {
            newVolume = play.crossfade_final_volume_in;
        }

        ch->SetVolume100(newVolume);

        if (newVolume >= play.crossfade_final_volume_in)
        {
            play.crossfading_in_channel = 0;
        }
    }

    ///////////////////////////////////////////////////////////////////////////
    // Do audio queue
    if (play.new_music_queue_size > 0)
    {
        for (int i = 0; i < play.new_music_queue_size; i++)
        {
            const ScriptAudioClip *clip = &game.audioClips[play.new_music_queue[i].audioClipIndex];
            int channel = find_free_audio_channel(clip, clip->defaultPriority, false, true);
            if (channel >= 0)
            {
                QueuedAudioItem itemToPlay = std::move(play.new_music_queue[i]);

                play.new_music_queue_size--;
                for (int j = i; j < play.new_music_queue_size; j++)
                {
                    play.new_music_queue[j] = std::move(play.new_music_queue[j + 1]);
                }

                play_audio_clip_direct(clip, channel, itemToPlay.priority, itemToPlay.repeat, 0, std::move(itemToPlay.cachedClip));
                i--;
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

// Applies a volume drop modifier to the clip, in accordance to its audio type
static void apply_volume_drop_to_clip(SoundClip *clip)
{
    if (clip->GetSourceAudioType() != AUDIOTYPE_UNDEFINED)
        clip->ApplyVolumeModifier(-(game.audioClipTypes[clip->GetSourceAudioType()].volume_reduction_while_speech_playing * 255 / 100));
}

static void queue_audio_clip_to_play(const ScriptAudioClip *clip, int priority, int repeat)
{
    if (play.new_music_queue_size >= MAX_QUEUED_MUSIC) {
        debug_script_log("Too many queued music, cannot add %s", clip->scriptName.GetCStr());
        return;
    }

    auto cachedClip = load_sound_clip(clip, (repeat != 0));
    if (cachedClip != nullptr)
    {
        play.new_music_queue[play.new_music_queue_size].audioClipIndex = clip->id;
        play.new_music_queue[play.new_music_queue_size].priority = priority;
        play.new_music_queue[play.new_music_queue_size].repeat = (repeat != 0);
        play.new_music_queue[play.new_music_queue_size].cachedClip = std::move(cachedClip);
        play.new_music_queue_size++;
    }
}

std::shared_ptr<SoundClip> play_audio_clip_direct(const ScriptAudioClip *clip, int channel, int priority, int repeat, int fromOffset, std::unique_ptr<SoundClip> &&soundfx)
{
    return play_audio_clip_direct(AudioPlaySetup(clip, clip ? clip->type : AUDIOTYPE_UNDEFINED, channel), priority, repeat, fromOffset, std::move(soundfx));
}

std::shared_ptr<SoundClip> play_audio_clip_direct(const AudioPlaySetup &aplay, int priority, int repeat, int fromOffset, std::unique_ptr<SoundClip> &&soundfx)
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
        if (play.crossfading_in_channel == aplay.AudioChannel)
        {
            play.crossfading_in_channel = 0;
        }
        return nullptr;
    }

    if (play.crossfading_in_channel == aplay.AudioChannel)
    {
        soundfx->SetVolume100(0);
    }

    // Mute the audio clip if fast-forwarding the cutscene
    if (play.fast_forward) 
    {
        soundfx->SetMute(true);

        // CHECKME!!
        // [IKM] According to the 3.2.1 logic the clip will restore
        // its value after cutscene, but only if originalVolAsPercentage
        // is not zeroed. Something I am not sure about: why does it
        // disable the clip under condition that there's more than one
        // channel for this audio type? It does not even check if
        // anything of this type is currently playing.
        if ((aplay.AudioType != AUDIOTYPE_UNDEFINED) && (game.audioClipTypes[aplay.AudioType].reservedChannels != 1))
            soundfx->SetVolume100(0);
    }

    if (!soundfx->PlayFrom(fromOffset))
    {
        debug_script_log("AudioClip.Play: failed to play sound file");
        return nullptr;
    }

    // Apply volume drop if any speech voice-over is currently playing
    // NOTE: there is a confusing logic in sound clip classes, that they do not use
    // any modifiers when begin playing, therefore we must apply this only after
    // playback was started.
    if (!play.fast_forward && play.speech_has_voice)
        apply_volume_drop_to_clip(soundfx.get());

    soundfx->SetPriority(priority);
    return AudioPlays::AddPlaybackToChannel(std::move(soundfx), aplay.AudioChannel, aplay.AudioPlaybackID);
}

void remove_clips_of_type_from_queue(int audioType) 
{
    int aa;
    for (aa = 0; aa < play.new_music_queue_size; aa++)
    {
        const ScriptAudioClip *clip = &game.audioClips[play.new_music_queue[aa].audioClipIndex];
        if ((audioType == SCR_NO_VALUE) || (clip->type == audioType))
        {
            play.new_music_queue_size--;
            for (int bb = aa; bb < play.new_music_queue_size; bb++)
                play.new_music_queue[bb] = std::move(play.new_music_queue[bb + 1]);
            aa--;
        }
    }
}

void update_queued_clips_volume(int audioType, int new_vol)
{
    for (int i = 0; i < play.new_music_queue_size; ++i)
    {
        // NOTE: if clip is uncached, the volume will be set from defaults when it is loaded
        SoundClip *sndclip = play.new_music_queue[i].cachedClip.get();
        if (sndclip)
        {
            const ScriptAudioClip *clip = &game.audioClips[play.new_music_queue[i].audioClipIndex];
            if (clip->type == audioType)
                sndclip->SetVolume100(new_vol);
        }
    }
}

std::shared_ptr<SoundClip> play_audio_clip_as_type(const AudioPlaySetup &aplay, int priority, int repeat, int fromOffset, bool queueIfNoChannel)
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
        channel = find_free_audio_channel(aplay, priority, !queueIfNoChannel, queueIfNoChannel);
    if (channel < 0)
    {
        if (queueIfNoChannel)
            queue_audio_clip_to_play(clip, priority, repeat);
        else
            debug_script_log("AudioClip.Play: no channels available to interrupt PRI:%d TYPE:%d", priority, aplay.AudioType);

        return nullptr;
    }

    return play_audio_clip_direct(AudioPlaySetup(aplay.Clip, aplay.AudioType, channel, aplay.AudioPlaybackID), priority, repeat, fromOffset);
}

std::shared_ptr<SoundClip> play_audio_clip(const ScriptAudioClip *clip, int priority, int repeat, int fromOffset, bool queueIfNoChannel)
{
    return play_audio_clip_as_type(AudioPlaySetup(clip, clip->type), priority, repeat, fromOffset, queueIfNoChannel);
}

std::shared_ptr<SoundClip> play_audio_clip(const AudioPlaySetup &aplay, int priority, int repeat, int fromOffset, bool queueIfNoChannel)
{
    return play_audio_clip_as_type(aplay, priority, repeat, fromOffset, queueIfNoChannel);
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

    if (play.crossfading_in_channel == chid)
        play.crossfading_in_channel = 0;
    if (play.crossfading_out_channel == chid)
        play.crossfading_out_channel = 0;
    // don't update 'crossFading' here as it is updated in all the cross-fading functions.
}



int get_volume_adjusted_for_distance(int volume, int sndX, int sndY, int sndMaxDist)
{
    int distx = playerchar->x - sndX;
    int disty = playerchar->y - sndY;
    int dist = (int)::sqrt((double)(distx*distx + disty*disty));

    // if they're quite close, full volume
    int wantvol = volume;

    if (dist >= AMBIENCE_FULL_DIST)
    {
        // get the relative volume
        wantvol = ((dist - AMBIENCE_FULL_DIST) * volume) / sndMaxDist;
        // closer is louder
        wantvol = volume - wantvol;
    }

    return wantvol;
}

void update_directional_sound_vol()
{
    for (int chnum = NUM_SPEECH_CHANS; chnum < game.numGameChannels; chnum++)
    {
        auto ch = AudioChans::GetAtChannelIfPlaying(chnum);
        if ((ch != nullptr) && (ch->GetEmitterPosition().X >= 0)) 
        {
            ch->ApplyDirectionalModifier(
                get_volume_adjusted_for_distance(ch->GetVolume255(), 
                    ch->GetEmitterPosition().X,
                    ch->GetEmitterPosition().Y,
                    ch->GetEmitterMaxDistance()) -
                ch->GetVolume255());
        }
    }
}

void stop_all_sound_and_music() 
{
    stop_voice_nonblocking();
    for (int i = 0; i < TOTAL_AUDIO_CHANNELS; ++i)
        stop_and_destroy_channel(i);
    // Sound queues
    for (int i = 0; i < MAX_QUEUED_MUSIC; ++i)
        play.new_music_queue[i] = QueuedAudioItem();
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
    apply_volume_drop_modifier(false);
}
// end scheduled music update functions
//=============================================================================

// add/remove the volume drop to the audio channels while speech is playing
void apply_volume_drop_modifier(bool applyModifier)
{
    for (int i = NUM_SPEECH_CHANS; i < game.numGameChannels; i++)
    {
        auto ch = AudioChans::GetAtChannelIfPlaying(i);
        if (ch && ch->GetSourceClipID() >= 0)
        {
            if (applyModifier)
                apply_volume_drop_to_clip(ch.get());
            else
                ch->ApplyVolumeModifier(0); // reset modifier
        }
    }
}

// Checks if speech voice-over is currently playing, and reapply volume drop to all other active clips
void update_volume_drop_if_voiceover()
{
    apply_volume_drop_modifier(play.speech_has_voice);
}

// Sync logical game channels with the audio backend:
// startup new assigned clips, apply changed parameters.
void sync_audio_playback()
{
    for (int i = 0; i < TOTAL_AUDIO_CHANNELS; ++i)
    { // update the playing channels, and dispose the finished / invalid ones
        auto ch = AudioChans::GetAtChannelIfPlaying(i);
        if (ch && !ch->Update())
        {
            AudioChans::DeleteClipOnChannel(i);
        }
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
