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
#include "ac/asset_helper.h"
#include "ac/common.h"
#include "ac/game.h"
#include "ac/gamesetup.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/global_audio.h"
#include "ac/lipsync.h"
#include "ac/path_helper.h"
#include "ac/dynobj/scriptobjects.h"
#include "debug/debug_log.h"
#include "debug/debugger.h"
#include "game/roomstruct.h"
#include "game/audio/gameaudiostate.h"
#include "main/engine.h"
#include "game/audio/game_audio.h"
#include "game/audio/game_audio.h"
#include "util/path.h"
#include "util/string_compat.h"
#include "util/time_util.h"

using namespace AGS::Common;
using namespace AGS::Engine;

extern GameSetupStruct game;
extern RoomStruct thisroom;
extern std::vector<SpeechLipSyncLine> splipsync;
extern int numLipLines, curLipLine, curLipLinePhoneme;


void SetSpeechVolume(int newvol)
{
    if ((newvol<0) || (newvol>255))
        quit("!SetSpeechVolume: invalid volume - must be from 0-255");

    newvol = newvol * 100 / 255; // speech volume was in 255-based units
    auto ch = gameaudio.GetAtChannel(SCHAN_SPEECH);
    if (ch)
        ch->SetVolume(newvol);
    play.dynamic_audio_type_volumes[AUDIOTYPE_SPEECH] = newvol;
}

int IsSpeechVoxAvailable() {
    return play.voice_avail ? 1 : 0;
}

int IsMusicVoxAvailable () {
    return play.separate_music_lib ? 1 : 0;
}

extern ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];

// Construct an asset name for the voice-over clip for the given character and cue id
static String get_cue_filename(int charid, int sndid)
{
    // Clip name generation rule:
    // Cut a small case 'c' prefix from the character's script name,
    // this is a ugly hack, but is still done, because in AGS
    // characters were traditionally named as 'cEgo'.
    // Naming format: use full script name (past the prefix),
    //            clip number (X) is separated by a dot:
    //            "CHARNAME.X"
    const char *charname = (charid >= 0) ? game.chars[charid].scrname.GetCStr()
        : "narrator";
    size_t from = (charname[0] == 'c') ? 1 : 0u;
    String charname_fix(charname + from, SIZE_MAX);
    
    const char *fmt_str = "%s.%d";
    String asset_filename = String::FromFormat(fmt_str, charname_fix.GetCStr(), sndid);
    return Path::ConcatPaths(get_voice_assetpath(), asset_filename);
}

static AssetPath find_voice_clip(const String &voice_name)
{
    // TODO: perhaps a better algorithm, allow any extension / sound format?
    // e.g. make a hashmap matching a voice name to a asset name
    std::array<const char*, 4> exts = {{ "mp3", "ogg", "wav", "flac" }};
    AssetPath apath = get_voice_over_assetpath(voice_name);
    bool found = false;
    for (auto *ext : exts)
    {
        apath.Name.Format("%s.%s", voice_name.GetCStr(), ext);
        found = AssetMgr->DoesAssetExist(apath);
        if (found)
            break;
    }

    if (!found) {
        debug_script_warn("Speech file not found: '%s'", voice_name.GetCStr());
        return AssetPath();
    }

    return apath;
}

// Play voice-over clip on the common channel;
// voice_name should be bare clip name without extension
static bool play_voice_clip_on_channel(const String &voice_name)
{
    gameaudio.RemovePlaybackOnChannel(SCHAN_SPEECH);

    AssetPath apath = find_voice_clip(voice_name);
    if (!apath)
        return false;

    auto voice_clip = load_sound_clip(apath, "", false);
    if (voice_clip != nullptr)
        voice_clip->SetClipInfo(-1, AUDIOTYPE_SPEECH, apath.Name, kAudioBundle_SpeechVox);

    if (!voice_clip || !voice_clip->Play()) {
        debug_script_warn("Speech load failure: '%s'", voice_name.GetCStr());
        return false;
    }

    voice_clip->SetVolume(play.dynamic_audio_type_volumes[AUDIOTYPE_SPEECH]);
    gameaudio.AddPlaybackToChannel(std::move(voice_clip), SCHAN_SPEECH);
    return true;
}

// Play voice-over clip and adjust audio volumes;
// voice_name should be bare clip name without extension
static bool play_voice_clip_impl(const String &voice_name, bool as_speech, bool is_blocking)
{
    if (!play_voice_clip_on_channel(voice_name))
        return false;
    if (!as_speech)
        return true;

    play.speech_has_voice = true;
    play.speech_voice_blocking = is_blocking;

    gameaudio.CancelSuppressedAudioUpdate();
    gameaudio.ApplyVolumeDropModifier(AUDIOTYPE_UNDEFINED, true);
    return true;
}

// Stop voice-over clip and schedule audio volume reset
static void stop_voice_clip_impl()
{
    // update the music in a bit (fixes two speeches follow each other
    // and music going up-then-down)
    gameaudio.ScheduleSuppressedAudioUpdate(Clock::now() + std::chrono::milliseconds(500));
    gameaudio.RemovePlaybackOnChannel(SCHAN_SPEECH);
}

bool play_voice_speech(int charid, int sndid)
{
    // don't play speech if we're skipping a cutscene
    if (!play.ShouldPlayVoiceSpeech())
        return false;

    String voice_file = get_cue_filename(charid, sndid);
    if (!play_voice_clip_impl(voice_file, true, true))
        return false;

    int ii;  // Compare the base file name to the .pam file name
    curLipLine = -1;  // See if we have voice lip sync for this line
    curLipLinePhoneme = -1;
    // (the sync data names the clips without the voice pack's folder)
    const String clip_name = Path::GetFilename(voice_file);
    for (ii = 0; ii < numLipLines; ii++) {
        if (clip_name.CompareNoCase(splipsync[ii].filename) == 0) {
            curLipLine = ii;
            break;
        }
    }
    // if the lip-sync is being used for voice sync, disable
    // the text-related lipsync
    if (numLipLines > 0)
        game.options[OPT_LIPSYNCTEXT] = 0;

    // change Sierra w/bgrnd  to Sierra without background when voice
    // is available (for Tierra)
    if ((game.options[OPT_SPEECHTYPE] == kSpeechStyle_SierraBackground) && (play.no_textbg_when_voice > 0)) {
        game.options[OPT_SPEECHTYPE] = kSpeechStyle_SierraTransparent;
        play.no_textbg_when_voice = 2;
    }
    return true;
}

bool play_voice_nonblocking(int charid, int sndid, bool as_speech)
{
    // don't play voice if we're skipping a cutscene
    if (!play.ShouldPlayVoiceSpeechNonBlocking())
        return false;
    // don't play voice if there's a blocking speech with voice-over already
    if (as_speech && play.IsBlockingVoiceSpeech())
        return false;

    String voice_file = get_cue_filename(charid, sndid);
    return play_voice_clip_impl(voice_file, as_speech, false);
}

std::shared_ptr<SoundClip> play_voice_clip_as_type(int charid, int sndid, int type, int chan, int priority, int repeat)
{
    // don't play voice if we're skipping a cutscene
    if (!play.ShouldPlayVoiceSpeechNonBlocking())
        return nullptr;

    String voice_file = get_cue_filename(charid, sndid);
    AssetPath apath = find_voice_clip(voice_file);
    if (!apath)
        return nullptr;

    ScriptAudioClip sc_clip; // pass temp dummy clip
    sc_clip.fileName = apath.Name;
    sc_clip.fileType = ScriptAudioClip::GetAudioFileTypeFromExt(Path::GetFileExtension(apath.Name).GetCStr());
    sc_clip.bundlingType = kAudioBundle_SpeechVox;
    return gameaudio.PlayClip(AudioPlaySetup(&sc_clip, type, chan), priority, repeat);
}

void stop_voice_speech()
{
    if (!play.speech_has_voice)
        return;

    stop_voice_clip_impl();

    // Reset lipsync
    curLipLine = -1;
    // Set back to Sierra w/bgrnd
    if (play.no_textbg_when_voice == 2)
    {
        play.no_textbg_when_voice = 1;
        game.options[OPT_SPEECHTYPE] = kSpeechStyle_SierraBackground;
    }
    play.speech_has_voice = false;
    play.speech_voice_blocking = false;
}

void stop_voice_nonblocking()
{
    if (!play.speech_has_voice)
        return;
    stop_voice_clip_impl();
    // Only reset speech flags if we are truly playing a non-blocking voice;
    // otherwise we might be inside blocking speech function and should let
    // it keep these flags to be able to finalize properly.
    // This is an imperfection of current speech implementation.
    if (!play.speech_voice_blocking)
    {
        play.speech_has_voice = false;
        play.speech_voice_blocking = false;
    }
}
