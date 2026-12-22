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
#include "game/audio/gameaudiostate.h"
#include "media/audio/audiodefines.h"
#include "media/audio/soundclip.h"
#include "util/string.h"
#include "util/time_util.h"

// Creates and registers an empty (stub) script audio playback object.
// This is useful if you want to return a non-working playback to script in case of failure.
ScriptAudioPlayback *create_empty_script_playback();
// Tells if this clip is allowed to be loaded and played.
bool is_audiotype_allowed_to_play(const ScriptAudioClip *aclip);
// Loads sound data, specified by the script's AudioClip object, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const ScriptAudioClip *audioClip, bool repeat);
// Loads sound data, specified by the AudioPlaySetup config, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const AGS::Engine::AudioPlaySetup &aplay, bool repeat);
// Loads sound data from the asset file, returns initialized SoundClip playback instance
std::unique_ptr<SoundClip> load_sound_clip(const AGS::Common::String &filename, AudioClipBundle bundleType, bool repeat);

void stop_all_sound_and_music();
void shutdown_sound();

#endif // __AGS_EE_MEDIA__AUDIO_H__
