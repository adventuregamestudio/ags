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
#include "ac/game.h"
#include "ac/gamesetupstruct.h"
#include "ac/dynobj/cc_dynamicobjectref.h"
#include "ac/dynobj/scriptobjects.h"
#include "debug/debug_log.h"
#include "media/audio/audio.h"
#include "util/math.h"

extern GameSetupStruct game;
extern ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];
extern CCAudioChannel ccDynamicAudioChannel;

bool AssertAudioType(ScriptAudioType *sc_audio_type, const char *api_name)
{
    if (sc_audio_type->id < 0 || static_cast<uint32_t>(sc_audio_type->id) >= game.audioClipTypes.size())
    {
        debug_script_error("%s: invalid audio type %d", api_name, sc_audio_type->id);
        return false;
    }
    return true;
}

int AudioType_GetID(ScriptAudioType *sc_audio_type)
{
    return sc_audio_type->id;
}

int AudioType_GetCrossfadeSpeed(ScriptAudioType *sc_audio_type)
{
    if (AssertAudioType(sc_audio_type, "AudioType.CrossfadeSpeed"))
        return game.audioClipTypes[sc_audio_type->id].CrossfadeSpeed;
    return 0;
}

void AudioType_SetCrossfadeSpeed(ScriptAudioType *sc_audio_type, int speed)
{
    if (AssertAudioType(sc_audio_type, "AudioType.CrossfadeSpeed"))
        Game_SetAudioTypeCrossfadeSpeed(sc_audio_type->id, speed);
}

int AudioType_GetChannelCount(ScriptAudioType *sc_audio_type)
{
    if (AssertAudioType(sc_audio_type, "AudioType.ReservedChannelCount"))
        return game.audioClipTypes[sc_audio_type->id].ReservedChannels;
    return 0;
}

ScriptAudioChannel *AudioType_GetChannel(ScriptAudioType *sc_audio_type, int chan_index)
{
    if (AssertAudioType(sc_audio_type, "AudioType.Channels"))
    {
        if (chan_index >= 0 && chan_index < game.audioClipTypes[sc_audio_type->id].ReservedChannels)
        {
            return &scrAudioChannel[game.GetFirstAudioChannelForType(sc_audio_type->id) + chan_index];
        }
    }
    return nullptr;
}

int AudioType_GetMaxPlaybackCount(ScriptAudioType *sc_audio_type)
{
    if (AssertAudioType(sc_audio_type, "AudioType.MaxPlaybackCount"))
        return game.audioClipTypes[sc_audio_type->id].MaxPlaybacks;
    return 0;
}

int AudioType_GetPlaybackCount(ScriptAudioType *sc_audio_type)
{
    if (AssertAudioType(sc_audio_type, "AudioType.PlaybackCount"))
        return AudioPlays::GetActivePlaysForType(sc_audio_type->id).size();
    return 0;
}

ScriptAudioPlayback *AudioType_GetPlayback(ScriptAudioType *sc_audio_type, int playback_index)
{
    if (AssertAudioType(sc_audio_type, "AudioType.Playbacks"))
    {
        const auto &playbacks = AudioPlays::GetActivePlaysForType(sc_audio_type->id);
        if (playback_index >= 0 && static_cast<uint32_t>(playback_index) < playbacks.size())
        {
            return playbacks[playback_index]->GetScriptPlayback();
        }
    }
    return nullptr;
}

int AudioType_GetVolume(ScriptAudioType *sc_audio_type)
{
    if (AssertAudioType(sc_audio_type, "AudioType.VolumeReductionDuringSpeech"))
        return game.audioClipTypes[sc_audio_type->id].Volume;
    return -1;
}

void AudioType_SetVolume(ScriptAudioType *sc_audio_type, int volume)
{
    if (AssertAudioType(sc_audio_type, "AudioType.VolumeReductionDuringSpeech"))
        Game_SetAudioTypeVolume(sc_audio_type->id, volume, VOL_BOTH);
}

int AudioType_GetSpeechVolumeFactor(ScriptAudioType *sc_audio_type)
{
    if (AssertAudioType(sc_audio_type, "AudioType.SpeechVolumeFactor"))
        return game.audioClipTypes[sc_audio_type->id].SpeechVolumeFactor;
    return 0;
}

void AudioType_SetSpeechVolumeFactor(ScriptAudioType *sc_audio_type, int volume_factor)
{
    if (AssertAudioType(sc_audio_type, "AudioType.SpeechVolumeFactor"))
    {
        volume_factor = Math::Clamp(volume_factor, 0, 100);
        game.audioClipTypes[sc_audio_type->id].SpeechVolumeFactor = volume_factor;
        update_volume_drop_if_voiceover(sc_audio_type->id);
    }
}

//=============================================================================
//
// Script API Functions
//
//=============================================================================

#include "debug/out.h"
#include "script/script_api.h"
#include "script/script_runtime.h"

RuntimeScriptValue Sc_AudioType_GetID(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetID);
}

RuntimeScriptValue Sc_AudioType_GetCrossfadeSpeed(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetCrossfadeSpeed);
}

RuntimeScriptValue Sc_AudioType_SetCrossfadeSpeed(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(ScriptAudioType, AudioType_SetCrossfadeSpeed);
}

RuntimeScriptValue Sc_AudioType_GetChannelCount(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetChannelCount);
}

RuntimeScriptValue Sc_AudioType_GetChannel(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_PINT(ScriptAudioType, ScriptAudioChannel, ccDynamicAudioChannel, AudioType_GetChannel);
}

RuntimeScriptValue Sc_AudioType_GetMaxPlaybackCount(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetMaxPlaybackCount);
}

RuntimeScriptValue Sc_AudioType_GetPlaybackCount(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetPlaybackCount);
}

RuntimeScriptValue Sc_AudioType_GetPlayback(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJAUTO_PINT(ScriptAudioType, ScriptAudioPlayback, AudioType_GetPlayback);
}

RuntimeScriptValue Sc_AudioType_GetVolume(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetVolume);
}

RuntimeScriptValue Sc_AudioType_SetVolume(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(ScriptAudioType, AudioType_SetVolume);
}

RuntimeScriptValue Sc_AudioType_GetSpeechVolumeFactor(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioType, AudioType_GetSpeechVolumeFactor);
}

RuntimeScriptValue Sc_AudioType_SetSpeechVolumeFactor(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(ScriptAudioType, AudioType_SetSpeechVolumeFactor);
}

void RegisterAudioTypeAPI()
{
    ScFnRegister audiotype_api[] = {
        { "AudioType::get_ID",             API_FN_PAIR(AudioType_GetID) },
        { "AudioType::get_CrossfadeSpeed", API_FN_PAIR(AudioType_GetCrossfadeSpeed) },
        { "AudioType::set_CrossfadeSpeed", API_FN_PAIR(AudioType_SetCrossfadeSpeed) },
        { "AudioType::get_ReservedChannelCount", API_FN_PAIR(AudioType_GetChannelCount) },
        { "AudioType::geti_Channels",      API_FN_PAIR(AudioType_GetChannel) },
        { "AudioType::get_MaxPlaybackCount", API_FN_PAIR(AudioType_GetMaxPlaybackCount) },
        { "AudioType::get_PlaybackCount",  API_FN_PAIR(AudioType_GetPlaybackCount) },
        { "AudioType::geti_Playbacks",     API_FN_PAIR(AudioType_GetPlayback) },
        { "AudioType::get_Volume",         API_FN_PAIR(AudioType_GetVolume) },
        { "AudioType::set_Volume",         API_FN_PAIR(AudioType_SetVolume) },
        { "AudioType::get_SpeechVolumeFactor", API_FN_PAIR(AudioType_GetSpeechVolumeFactor) },
        { "AudioType::set_SpeechVolumeFactor", API_FN_PAIR(AudioType_SetSpeechVolumeFactor) },
    };

    ccAddExternalFunctions(audiotype_api);
}
