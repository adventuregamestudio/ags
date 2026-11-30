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
#include "ac/dynobj/scriptaudiochannel.h"
#include "media/audio/ambientsound.h"
#include "media/audio/audiodefines.h"
#include "media/audio/soundclip.h"
#include "util/string.h"
#include "util/time_util.h"

class AudioChans
{
public:
    // Gets a clip from the channel
    static SoundClip *GetChannel(int index);
    // Gets a clip from the channel but only if it's in playback state
    static SoundClip *GetChannelIfPlaying(int index);
    // Assign new clip to the channel
    static SoundClip *SetChannel(int index, std::unique_ptr<SoundClip> &&clip);
    // Move clip from one channel to another, clearing the first channel
    static SoundClip *MoveChannel(int to, int from);
    // Deletes any clip and frees the channel
    static void       DeleteClipOnChannel(int index);

    // Tells if channel has got a clip; does not care about its state
    static inline bool ChannelHasClip(int index) { return GetChannel(index) != nullptr; }
    // Tells if channel has got a clip and clip is in playback state
    static inline bool ChannelIsPlaying(int index) { return GetChannelIfPlaying(index) != nullptr; }

private:
    AudioChans() = delete;
    ~AudioChans() = delete;
};

// Helper struct, pairing audio clip and play start setting overrides
struct AudioPlaySetup
{
    const ScriptAudioClip *Clip = nullptr;
    int AudioType = AUDIOTYPE_UNDEFINED;

    AudioPlaySetup() = default;
    AudioPlaySetup(const ScriptAudioClip *clip)
        : Clip(clip), AudioType(clip ? clip->type : AUDIOTYPE_UNDEFINED) {}
    AudioPlaySetup(const ScriptAudioClip *clip, int audio_type)
        : Clip(clip), AudioType(audio_type) {}
};


void        calculate_reserved_channel_count();
int         get_playback_start_volume(const AudioPlaySetup &aplay);
void        start_fading_in_new_track_if_applicable(int fadeInChannel, const AudioPlaySetup &aplay);
void        stop_or_fade_out_channel(int fadeOutChannel, int fadeInChannel = -1, const AudioPlaySetup &aplay = {});
// Loads sound data, specified by the script's AudioClip object, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const ScriptAudioClip *audioClip, bool repeat);
// Loads sound data, specified by the AudioPlaySetup config, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const AudioPlaySetup &aplay, bool repeat);
// Loads sound data from the asset file, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const AGS::Common::String &filename, uint8_t bundleType, bool repeat);
void        remove_clips_of_type_from_queue(int audioType);
void        update_queued_clips_volume(int audioType, int new_vol);
// Checks if speech voice-over is currently playing, and reapply volume drop to all other active clips
void        update_volume_drop_if_voiceover();
// Loads sound, specified by the script's AudioClip object, selects playback settings
// based on the clip's audio type, looks up for the free channel to begin playback in.
// If there's no suitable channel then optionally adds the clip into the queue,
// otherwise fails.
ScriptAudioChannel* play_audio_clip(const ScriptAudioClip *clip, int priority, int repeat, int fromOffset = 0, bool queueIfNoChannel = false);
// Loads sound, specified by the AudioPlaySetup config, selects playback settings
// based on the clip's audio type, looks up for the free channel to begin playback in.
// If there's no suitable channel then optionally adds the clip into the queue,
// otherwise fails.
ScriptAudioChannel *play_audio_clip(const AudioPlaySetup &aplay, int channel, int priority, int repeat, int fromOffset = 0, bool queueIfNoChannel = false);
// Loads sound, specified by the audio clip's index, selects playback settings
// based on the clip's audio type, looks up for the free channel to begin playback in.
// If there's no suitable channel then fails.
ScriptAudioChannel* play_audio_clip_by_index(int audioClipIndex);
// Loads sound, specified by the script's AudioClip object, and begins playback on the given channel.
// Optionally provides a already loaded SoundClip object, in which case ScriptAudioClip is used only
// for the reference.
ScriptAudioChannel *play_audio_clip_direct(const ScriptAudioClip *clip, int channel, int priority, int repeat, int fromOffset = 0, std::unique_ptr<SoundClip> &&soundfx = nullptr);
// Loads sound, specified by the AudioPlaySetup config, and begins playback on the given channel.
// Optionally provides a already loaded SoundClip object, in which case AudioPlaySetup is used only
// for the reference.
ScriptAudioChannel *play_audio_clip_direct(const AudioPlaySetup &aplay, int channel, int priority, int repeat, int fromOffset = 0, std::unique_ptr<SoundClip> &&soundfx = nullptr);
void        stop_and_destroy_channel_ex(int chid, bool resetLegacyMusicSettings);
void        stop_and_destroy_channel (int chid);

// ***** BACKWARDS COMPATIBILITY WITH OLD AUDIO SYSTEM ***** //
int         get_old_style_number_for_sound(int sound_number);
std::unique_ptr<SoundClip> load_sound_clip_from_old_style_number(bool isMusic, int indexNumber, bool repeat);

//=============================================================================

int         get_volume_adjusted_for_distance(int volume, int sndX, int sndY, int sndMaxDist);
void        update_directional_sound_vol();
void        update_ambient_sound_vol ();
// Tells if the audio type is allowed to play with regards to current sound config
bool        is_audiotype_allowed_to_play(AudioFileType type);
// Loads sound data referenced by audio clip item, and starts playback;
// returns NULL on failure
std::unique_ptr<SoundClip> load_sound_and_play(const ScriptAudioClip *aclip, bool repeat);
void        stop_all_sound_and_music();
void        shutdown_sound();
int         play_sound(int val1);

//=============================================================================

// This is an indicator of a music played by an old audio system
// (to distinguish from the new system API); if it is not set, then old API
// should "think" that no music is played regardless of channel state
// TODO: refactor this and hide behind some good interface to prevent misuse!
extern int current_music_type;

void        clear_music_cache();
void        play_next_queued();
int         calculate_max_volume();
// add/remove the volume drop to the audio channels while speech is playing
void        apply_volume_drop_modifier(bool applyModifier);
// syncs logical audio channels with the audio backend state
void        sync_audio_playback();
// Update the music, and advance the crossfade on a step
// (this should only be called once per game loop);
void        update_audio_system_on_game_loop ();
void        stopmusic();
void        update_music_volume();
void        post_new_music_check();
// Sets up the crossfading for playing the new music track,
// and returns the channel number to use; the channel is guaranteed to be free
int         prepare_for_new_music ();
// Gets audio clip from legacy music number, which also may contain queue flag
const ScriptAudioClip *get_audio_clip_for_music(int mnum);
std::unique_ptr<SoundClip> load_music_from_disk(int mnum, bool doRepeat);
void        newmusic(int mnum);

extern void cancel_scheduled_music_update();
extern void schedule_music_update_at(AGS::Engine::Clock::time_point);
extern void postpone_scheduled_music_update_by(std::chrono::milliseconds);

// crossFading is >0 (channel number of new track), or -1 (old
// track fading out, no new track)
extern int crossFading, crossFadeVolumePerStep, crossFadeStep;
extern int crossFadeVolumeAtStart;

extern std::unique_ptr<SoundClip> cachedQueuedMusic;

extern std::array<AmbientSound, MAX_GAME_CHANNELS> ambient;

#endif // __AGS_EE_MEDIA__AUDIO_H__
