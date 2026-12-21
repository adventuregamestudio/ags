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
#ifndef __AGS_EE_MEDIA__AUDIO_H__
#define __AGS_EE_MEDIA__AUDIO_H__

#include <array>
#include <memory>
#include "ac/common_defines.h"
#include "ac/dynobj/scriptaudioclip.h"
#include "ac/dynobj/scriptobjects.h"
#include "media/audio/audiodefines.h"
#include "media/audio/soundclip.h"
#include "util/string.h"
#include "util/time_util.h"

// Helper struct, pairing audio clip and play start setting overrides
struct AudioPlaySetup
{
    const ScriptAudioClip *Clip = nullptr;
    int AudioType = AUDIOTYPE_UNDEFINED;
    int AudioChannel = -1;
    int AudioPlaybackID = -1;

    AudioPlaySetup() = default;
    explicit AudioPlaySetup(const ScriptAudioClip *clip)
        : Clip(clip), AudioType(clip ? clip->type : AUDIOTYPE_UNDEFINED) {}
    AudioPlaySetup(const ScriptAudioClip *clip, int audio_type)
        : Clip(clip), AudioType(audio_type) {}
    AudioPlaySetup(const ScriptAudioClip *clip, int audio_type, int audio_chan, int audio_playid = -1)
        : Clip(clip), AudioType(audio_type), AudioChannel(audio_chan), AudioPlaybackID(audio_playid) {}
};

// Defines a single crossfade state of a single active playback
struct CrossfadeState
{
    std::shared_ptr<SoundClip> Playback;
    int TargetVolume = 0;
    int VolumeStep = 0;

    CrossfadeState() = default;
    CrossfadeState(std::shared_ptr<SoundClip> &playback, int target_volume, int step)
        : Playback(playback), TargetVolume(target_volume), VolumeStep(step) {}
};

namespace AudioPlays
{
    // Adds a clip to the list of active playbacks; optionally specifies exact playback slot
    std::shared_ptr<SoundClip> AddPlayback(std::unique_ptr<SoundClip> &&clip, int playback_id = -1);
    // Adds a clip to the list of active playbacks,
    // and immediately puts it on the given channel; optionally specifies exact playback slot
    std::shared_ptr<SoundClip> AddPlaybackToChannel(std::unique_ptr<SoundClip> &&clip, int chan_id, int playback_id = -1);
    // Adds a clip to the queue of playbacks; optionally specifies exact playback slot
    std::shared_ptr<SoundClip> AddPlaybackToQueue(std::unique_ptr<SoundClip> &&clip, int playback_id = -1);
    // Gets a clip of this playback index
    std::shared_ptr<SoundClip> GetPlayback(int playback_id);
    // Provides a list of active playbacks, which are placed on channels
    const std::vector<std::shared_ptr<SoundClip>> &GetActivePlays();
    // Provides a list of active playbacks for the given type
    const std::vector<std::shared_ptr<SoundClip>> &GetActivePlaysForType(int type_id);
    // Provides a list of scheduled playbacks, which wait till be started on a channel
    const std::vector<std::shared_ptr<SoundClip>> &GetQueue();
    // Provides a map of crossfade states, where keys are playback ids
    const std::unordered_map<int, CrossfadeState> &GetCrossfades();
    // Moves the queued playback item to the respective channel
    void MoveQueuedPlaybackToChannel(size_t queue_index, int chan_id);
    // Begins fade-in of the given active playback from start volume to target volume
    void StartCrossfadeIn(int playback_id, int target_volume, int step);
    // Begins fade-out of the given active playback from current volume to zero;
    // after the target volume is reached, the playback will be stopped and removed automatically
    void StartCrossfadeOut(int playback_id, int step, bool remove_if_inactive);
    // Removes a clip from the list of active playbacks.
    // This also invalidates the connected AudioPlayback script object, if one was created.
    void RemovePlayback(int playback_id);
    // Removes all playbacks, both active and queued.
    void RemoveAllPlaybacks();
    // Creates and registers an empty (stub) script audio playback object.
    // This is useful if you want to return a non-working playback to script in case of failure.
    ScriptAudioPlayback *CreateEmptyScriptPlayback();
}

namespace AudioChans
{
    // Gets a clip from the channel
    std::shared_ptr<SoundClip> GetAtChannel(int index);
    // Gets a clip from the channel but only if it's in playback state
    std::shared_ptr<SoundClip> GetAtChannelIfPlaying(int index);
    // Gets playback index from channel's index, or -1 if there's no playback
    int GetPlaybackIDFromChan(int index);
    // Gets channel index from playback's index, or -1 if playback is not on channel
    int GetChannelIDFromPlayback(int index);
    // Assign new clip to the channel
    void SetToChannel(int index, std::shared_ptr<SoundClip> &clip);
    // Move clip from one channel to another, clearing the first channel
    std::shared_ptr<SoundClip> MoveChannel(int to, int from);
    // Deletes any clip and frees the channel
    void DeleteClipOnChannel(int index);

    // Tells if channel has got a clip; does not care about its state
    inline bool ChannelHasClip(int index) { return GetAtChannel(index) != nullptr; }
    // Tells if channel has got a clip and clip is in playback state
    inline bool ChannelIsPlaying(int index) { return GetAtChannelIfPlaying(index) != nullptr; }
};

struct GameSetupStruct;

void        init_game_audio(const GameSetupStruct &game);
void        stop_or_fade_out_channel(int chan_id);
// Loads sound data, specified by the script's AudioClip object, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const ScriptAudioClip *audioClip, bool repeat);
// Loads sound data, specified by the AudioPlaySetup config, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const AudioPlaySetup &aplay, bool repeat);
// Loads sound data from the asset file, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const AGS::Common::String &filename, AudioClipBundle bundleType, bool repeat);
void        remove_clips_of_type_from_queue(int audioType);
// Loads sound, specified by the script's AudioClip object, selects playback settings
// based on the clip's audio type, looks up for the free channel to begin playback in.
// If there's no suitable channel then optionally adds the clip into the queue,
// otherwise fails.
std::shared_ptr<SoundClip> play_audio_clip(const ScriptAudioClip *clip, int priority, int repeat, int fromOffset = 0, bool queueIfNoChannel = false);
// Loads sound, specified by the AudioPlaySetup config, selects playback settings
// based on the clip's audio type, looks up for the free channel to begin playback in.
// If there's no suitable channel then optionally adds the clip into the queue,
// otherwise fails.
std::shared_ptr<SoundClip> play_audio_clip(const AudioPlaySetup &aplay, int priority, int repeat, int fromOffset = 0, bool queueIfNoChannel = false);
// Loads sound, specified by the audio clip's index, selects playback settings
// based on the clip's audio type, looks up for the free channel to begin playback in.
// If there's no suitable channel then fails.
std::shared_ptr<SoundClip> play_audio_clip_by_index(int audioClipIndex);
// Loads sound, specified by the script's AudioClip object, and begins playback on the given channel.
// Optionally provides a already loaded SoundClip object, in which case ScriptAudioClip is used only
// for the reference.
std::shared_ptr<SoundClip> play_audio_clip_direct(const ScriptAudioClip *clip, int channel, int priority, bool repeat, int fromOffset = 0, std::unique_ptr<SoundClip> &&soundfx = nullptr);
// Loads sound, specified by the AudioPlaySetup config, and begins playback on the given channel.
// Optionally provides a already loaded SoundClip object, in which case AudioPlaySetup is used only
// for the reference.
std::shared_ptr<SoundClip> play_audio_clip_direct(const AudioPlaySetup &aplay, int priority, bool repeat, int fromOffset = 0, std::unique_ptr<SoundClip> &&soundfx = nullptr);

void        stop_and_destroy_channel (int chid);

//=============================================================================

// Get multiplicative factor, in percents, for the volume, depending on the distance from emitter;
// max_dist parameter determines the distance at which the volume becomes zero
int         get_volume_factor_for_distance(int emitter_x, int emitter_y, int max_dist);
void        update_directional_sound_vol();
// Tells if the audio type is allowed to play with regards to current sound config
bool        is_audiotype_allowed_to_play(AudioFileType type);
void        stop_all_sound_and_music();
void        shutdown_sound();

//=============================================================================

// Add/remove the volume drop to the audio types while speech is playing
void        apply_volume_drop_modifier(int audio_type, bool apply_drop);
// Checks if speech voice-over is currently playing, and reapply volume drop to all other active clips
void        update_volume_drop_if_voiceover(int audio_type);
// Apply audio type volume modifier to all its active playbacks;
// passing AUDIOTYPE_UNDEFINED will update all playbacks regardless of type
void        update_audio_playback_volume(int audio_type = AUDIOTYPE_UNDEFINED);
// Apply audio type volume modifier to all queued playbacks;
// passing AUDIOTYPE_UNDEFINED will update all playbacks regardless of type
void        update_audio_queue_volume(int audio_type = AUDIOTYPE_UNDEFINED);

// Syncs logical audio channels with the audio backend state
void        sync_audio_playback();
void        update_audio_system_on_game_loop();

extern void cancel_scheduled_music_update();
extern void schedule_music_update_at(AGS::Engine::Clock::time_point);
extern void postpone_scheduled_music_update_by(std::chrono::milliseconds);

#endif // __AGS_EE_MEDIA__AUDIO_H__
