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
//
// GameAudioState class controls game's logical audio state.
// It holds a collection of active playbacks, queued playbacks and crossfades;
// lets start or queue a new playback, controls occupation of channels.
// This class does not actually play any sound data, that is done by the
// AudioPlayer class (a part of "audio core"). GameAudioState depicts the
// logical state of the game's audio system how the game script sees it.
//
// Playbacks are implemented as SoundClip instances, which are also a glue
// between individual playback config and audio backend.
//
// GameAudioState's Update() method is to be run on each game tick. It
// increments any progress (such as crossfades), removes stopped items from
// their channels and places queued items onto the freed channels.
// Update() also syncronizes SoundClips with their backend counterparts.
//
//=============================================================================
#ifndef __AGS_EE_GAME__GAMEAUDIOSTATE_H__
#define __AGS_EE_GAME__GAMEAUDIOSTATE_H__
#include <array>
#include <memory>
#include <unordered_map>
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/dynobj/scriptaudioclip.h"
#include "game/audio/soundclip.h"
#include "util/indexedobjectpool.h"
#include "util/time_util.h"

// Total number of channels: game chans + utility chans
#define TOTAL_AUDIO_CHANNELS      MAX_GAME_CHANNELS
// Number of game channels reserved for speech voice-over
#define NUM_SPEECH_CHANS          1
// Fixed audio channel ID used for speech
#define SCHAN_SPEECH              0

// Used in locational sounds (FIXME: rename)
#define AMBIENCE_FULL_DIST 25

namespace AGS
{
namespace Engine
{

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


class GameAudioState
{
public:
    GameAudioState(const GameSetupStruct &game, GamePlayState &play);

    // Fully resets the state, and reinitilizes channel arrays if fixed sizes from game settings.
    void Init();

    // Provides a list of active playbacks, which are placed on channels
    const std::vector<std::shared_ptr<SoundClip>> &GetActivePlays();
    // Provides a list of active playbacks for the given type
    const std::vector<std::shared_ptr<SoundClip>> &GetActivePlaysForType(int type_id);
    // Provides a map of crossfade states, where keys are playback ids
    const std::unordered_map<int, CrossfadeState> &GetCrossfades();
    // Provides a list of scheduled playbacks, which wait till be started on a channel
    const std::vector<std::shared_ptr<SoundClip>> &GetQueue();

    // Gets a clip of this playback index
    std::shared_ptr<SoundClip> GetPlayback(int playback_id);
    // Gets a clip from the channel
    std::shared_ptr<SoundClip> GetAtChannel(int index);
    // Gets a clip from the channel but only if it's in playback state
    std::shared_ptr<SoundClip> GetAtChannelIfPlaying(int index);
    // Tells if channel has got a clip; does not care about its state
    inline bool ChannelHasClip(int index) { return GetAtChannel(index) != nullptr; }
    // Tells if channel has got a clip and clip is in playback state
    inline bool ChannelIsPlaying(int index) { return GetAtChannelIfPlaying(index) != nullptr; }
    // Gets playback index from channel's index, or -1 if there's no playback
    int GetPlaybackIDFromChan(int index);
    // Gets channel index from playback's index, or -1 if playback is not on channel
    int GetChannelIDFromPlayback(int index);

    // Loads sound, specified by the script's AudioClip object, selects playback settings
    // based on the clip's audio type, looks up for the free channel to begin playback in.
    // If there's no suitable channel then optionally adds the clip into the queue,
    // otherwise fails.
    std::shared_ptr<SoundClip> PlayClip(const ScriptAudioClip *clip, int priority, int repeat, int start_pos = 0, bool do_queue = false);
    // Loads sound, specified by the AudioPlaySetup config, selects playback settings
    // based on the clip's audio type, looks up for the free channel to begin playback in.
    // If there's no suitable channel then optionally adds the clip into the queue,
    // otherwise fails.
    std::shared_ptr<SoundClip> PlayClip(const AudioPlaySetup &aplay, int priority, int repeat, int start_pos = 0, bool do_queue = false);
    // Loads sound, specified by the audio clip's index, selects playback settings
    // based on the clip's audio type, looks up for the free channel to begin playback in.
    // If there's no suitable channel then fails.
    std::shared_ptr<SoundClip> PlayClipByIndex(int clip_index);
    // Loads sound, specified by the script's AudioClip object, and begins playback on the given channel.
    // Optionally provides a already loaded SoundClip object, in which case ScriptAudioClip is used only
    // for the reference.
    std::shared_ptr<SoundClip> PlayClipDirect(const ScriptAudioClip *clip, int channel, int priority, bool repeat, int start_pos = 0, std::unique_ptr<SoundClip> &&soundfx = nullptr);
    // Loads sound, specified by the AudioPlaySetup config, and begins playback on the given channel.
    // Optionally provides a already loaded SoundClip object, in which case AudioPlaySetup is used only
    // for the reference.
    std::shared_ptr<SoundClip> PlayClipDirect(const AudioPlaySetup &aplay, int priority, bool repeat, int start_pos = 0, std::unique_ptr<SoundClip> &&soundfx = nullptr);

    // Adds a clip to the list of active playbacks,
    // and immediately puts it on the given channel; optionally specifies exact playback slot
    std::shared_ptr<SoundClip> AddPlaybackToChannel(std::unique_ptr<SoundClip> &&clip, int chan_id, int playback_id = -1);
    // Adds a clip to the queue of playbacks; optionally specifies exact playback slot
    std::shared_ptr<SoundClip> AddPlaybackToQueue(std::unique_ptr<SoundClip> &&clip, int playback_id = -1);

    // Begins fade-in of the given active playback from start volume to target volume
    void StartCrossfadeIn(int playback_id, int target_volume, int step);
    // Begins fade-out of the given active playback from current volume to zero;
    // after the target volume is reached, the playback will be stopped and removed automatically
    void StartCrossfadeOut(int playback_id, int step, bool remove_if_inactive);

    // Instantly removes and disposes a playback by id.
    // This also invalidates the connected AudioPlayback script object, if one was created.
    void RemovePlayback(int playback_id);
    // Instantly removes and disposes a playback found on the given channel.
    // This also invalidates the connected AudioPlayback script object, if one was created.
    void RemovePlaybackOnChannel(int chan_id);
    // Instantly abort and dispose all playbacks (active or queued) in the audio system.
    void RemoveAllPlaybacks();
    // Instantly abort and dispose all playbacks (active or queued) of the given type.
    void RemoveAllPlaybacksOfType(int audio_type);

    // Stops the playback by id, optionally fading it out over time,
    // according to the audio type's settings.
    // Returns positive if fade-out have started, false otherwise.
    bool StopFadePlayback(int playback_id);
    // Stops all playbacks in the audio system, optionally fading them out over time,
    // according to the audio type's settings. Removes playbacks from queue.
    void StopFadeAllPlaybacks();
    // Stops all playbacks of the given type, optionally fading them out over time,
    // according to the audio type's settings. Removes playbacks from queue.
    void StopFadeAllPlaybacksOfType(int audio_type);
    
    // Checks whether the playback's type has a crossfade setting;
    // if it does then start fade out of this playback,
    // otherwise stops the playback immediately.
    // Returns positive if fade-out have started, false otherwise.
    bool StopOrFadeOutChannel(int chan_id);

    // Suppressed audio state takes place when a speech is playing:
    // during this state all affected playbacks (depends on type settings)
    // will have their volume adjusted by a factor (usually - made lower).
    // TODO: these must not be exposed in public api, process this fully internally,
    // detecting speech clips start and finish.
    void ApplyVolumeDropIfVoiceOver(int audio_type);
    // Add/remove the volume drop to the playbacks while speech is playing
    void ApplyVolumeDropModifier(int audio_type, bool apply_drop);
    // Cancels scheduled audio update: audio remains suppressed
    void CancelSuppressedAudioUpdate();
    // Postpones scheduled audio update: audio will be restored afterwards
    void PostponeSuppressedAudioUpdate(std::chrono::milliseconds duration);
    // Schedule scheduled audio update: audio will be restored at this time
    void ScheduleSuppressedAudioUpdate(const Clock::time_point &at);

    // Updates logical audio state once.
    // Syncs logical audio playbacks with the audio backend state.
    // Processes audio queue, progresses crossfades.
    // This is intended to be run when the game is updated.
    void Update();
    // Updates current state only, not progressing anything.
    // This re-initializes any dynamic derived values (that depend purely on other values).
    void UpdateCurrentState(int audio_type = AUDIOTYPE_UNDEFINED);
    // Syncs logical audio playbacks with the audio backend state only;
    // does not progress any logical states (queue, crossfade).
    void UpdateSyncPlaybackOnly();

private:
    // Various volume adjustments done right before SoundClip is set onto the channel
    void AdjustVolumeBeforePlay(SoundClip *soundfx);
    // Finds a suitable audio channel to play on. This might be a free channel,
    // or an occupied channel which playback could be replaced
    int  FindAudioChannelForPlay(const AudioPlaySetup &aplay, int priority, bool override_equal_priority,
        bool for_queue);
    // Get multiplicative factor, in percents, for the volume, depending on the distance from emitter;
    // max_dist parameter determines the distance at which the volume becomes zero
    int  GetVolumeFactorForDistance(const Point &listener_pos, int emitter_x, int emitter_y, int max_dist);

    inline bool IsPlaybackActive(int playback_id) { return _playbackIDToRef.count(playback_id) > 0; }
    // Adds a clip to the list of active playbacks; optionally specifies exact playback slot
    std::shared_ptr<SoundClip> AddPlayback(std::unique_ptr<SoundClip> &&clip, int playback_id = -1);
    // Make playback active and place it on a channel
    void SetPlaybackToChannel(std::shared_ptr<SoundClip> &clip, int chan_id);
    // Moves the queued playback item to the respective channel
    void MoveQueuedPlaybackToChannel(size_t queue_index, int chan_id);
    // Remove playback from active playbacks or queue; still keeps it in the playbacks pool
    void RemovePlaybackActivesAndQueue(int playback_id);

    // Assign the given playback to the channel
    void SetPlaybackOnChannel(int index, std::shared_ptr<SoundClip> &clip);

    // Checks whether the playback's type has a crossfade setting,
    // and if so then begins the fade-in of this playback.
    // Returns positive if fade-in have started, false otherwise.
    bool StartFadeInChannel(int chan_id);

    // Loads sound, specified by the AudioPlaySetup config, selects playback settings
    // based on the clip's audio type, then puts the playback into queue.
    std::shared_ptr<SoundClip> QueueClip(const AudioPlaySetup &aplay, int priority, int repeat, int start_pos);
    // Removes all playbacks from queue
    void RemoveQueue();
    // Removes any playbacks of the given type from the queue
    void RemovePlaybacksOfTypeFromQueue(int audio_type);

    // Applies volume factor to all the active playbacks
    void UpdatePlaybackVolumeFactor(int audio_type);
    // Restore audio volume if the speech is not playing
    void ProcessSuppressedAudioUpdate();
    // Syncs logical audio playbacks with the audio backend state.
    void SyncAudioPlayback();
    // Updates volumes of playbacks that have "emitter position" set.
    void UpdateDirectionalVolume(int audio_type = AUDIOTYPE_UNDEFINED);
    // Updates logical state of the active playbacks
    void UpdatePlaybackState();

    // Game data reference
    const GameSetupStruct &_game;
    GamePlayState &_play;

    //
    // Sound playbacks and channels management.
    //
    // AudioPlaybackPool is used to store all playbacks, both active and queued.
    // Their order is arbitrary and does not matter for the game logic nor script.
    typedef IndexedObjectPool<std::shared_ptr<SoundClip>, int32_t, -1> AudioPlaybackPool;
    AudioPlaybackPool _playbacks;
    std::array<std::shared_ptr<SoundClip>, TOTAL_AUDIO_CHANNELS> _channels;
    std::array<int, TOTAL_AUDIO_CHANNELS> _chanIDToPlaybackID;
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
    std::unordered_map<int, PlaybackRef> _playbackIDToRef;
    // Active playbacks are the ones that are currently playing (placed on channels).
    // They are stored in the order they started, and used for exporting this list to script.
    // TODO: consider also keeping fading-out playbacks here. Currently they are split out,
    // and detached from script. If we decide to keep these exposed, we will need some kind
    // of a indicator for them, such as a "state" or "role" property that would let users know
    // that they are about to be removed by crossfade mechanic.
    std::vector<std::shared_ptr<SoundClip>> _activePlays;
    std::vector<std::vector<std::shared_ptr<SoundClip>>> _activePlaysPerType;
    // Queued playbacks (use vector, because they may be started or removed from the middle too).
    std::vector<std::shared_ptr<SoundClip>> _audioQueue;
    std::unordered_map<int, CrossfadeState> _crossfades;

    // Audio update is scheduled when the voice speech stops;
    // we do a small delay before reverting any volume adjustments
    bool _suppressedAudioUpdateScheduled = false;
    Clock::time_point _suppressedAudioUpdateAt = {};
};

} // namespace Engine
} // namespace AGS

extern AGS::Engine::GameAudioState gameaudio;

#endif // __AGS_EE_GAME__GAMEAUDIOSTATE_H__
