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
#include "ac/audioclip.h"
#include "ac/asset_helper.h"
#include "ac/audiochannel.h"
#include "ac/common.h" // quitprintf
#include "ac/game.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/properties.h"
#include "ac/string.h"
#include "ac/dynobj/cc_dynamicobjectref.h"
#include "data/assetmanager.h"
#include "game/audio/gameaudiostate.h"
#include "game/audio/game_audio.h"
#include "script/runtimescriptvalue.h"

using namespace AGS::Common;
using namespace AGS::Engine;

extern GameSetupStruct game;
extern std::vector<ScriptAudioType> scrAudioTypes;
extern ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];
extern CCAudioClip ccDynamicAudioClip;
extern CCAudioChannel ccDynamicAudioChannel;
extern CCAudioType ccDynamicAudioType;

int AudioClip_GetID(ScriptAudioClip *clip)
{
    return clip->id;
}

const char *AudioClip_GetScriptName(ScriptAudioClip *clip)
{
    return CreateNewScriptString(clip->scriptName);
}

int AudioClip_GetDefaultPriority(ScriptAudioClip *clip)
{
    return clip->defaultPriority;
}

int AudioClip_GetDefaultRepeat(ScriptAudioClip *clip)
{
    return clip->defaultRepeat;
}

int AudioClip_GetDefaultVolume(ScriptAudioClip *clip)
{
    return clip->defaultVolume;
}

int AudioClip_GetFileType(ScriptAudioClip *clip)
{
    return clip->fileType;
}

ScriptAudioType *AudioClip_GetType(ScriptAudioClip *clip)
{
    return (clip->type >= 0 && static_cast<uint32_t>(clip->type) < game.audioClipTypes.size()) ?
        &scrAudioTypes[clip->type] : nullptr;
}

int AudioClip_GetTypeID(ScriptAudioClip *clip)
{
    return clip->type;
}

int AudioClip_GetIsAvailable(ScriptAudioClip *clip)
{
    return AssetMgr->DoesAssetExist(get_audio_clip_assetpath(clip->bundlingType, clip->fileName)) ? 1 : 0;
}

void AudioClip_Stop(ScriptAudioClip *clip)
{
    for (int i = NUM_SPEECH_CHANS; i < game.GetAudioChannelCount(); i++)
    {
        auto ch = gameaudio.GetAtChannelIfPlaying(i);
        if ((ch != nullptr) && (ch->GetSourceClipID() == clip->id))
        {
            AudioChannel_Stop(&scrAudioChannel[i]);
        }
    }
}

inline void AudioClip_SetPlayParams(ScriptAudioClip *clip, int &priority, int &repeat)
{
    if (priority == SCR_NO_VALUE)
        priority = clip->defaultPriority;
    if (repeat == SCR_NO_VALUE)
        repeat = clip->defaultRepeat;
}

ScriptAudioPlayback* AudioClip_Play(ScriptAudioClip *clip, int priority, int repeat)
{
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(clip, priority, repeat, 0, false);
    return aplay ? aplay->GetScriptPlayback() : create_empty_script_playback();
}

ScriptAudioPlayback* AudioClip_PlayFrom(ScriptAudioClip *clip, int position, int priority, int repeat)
{
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(clip, priority, repeat, position, false);
    return aplay ? aplay->GetScriptPlayback() : create_empty_script_playback();
}

ScriptAudioPlayback* AudioClip_PlayQueued(ScriptAudioClip *clip, int priority, int repeat)
{
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(clip, priority, repeat, 0, true);
    return aplay ? aplay->GetScriptPlayback() : create_empty_script_playback();
}

ScriptAudioPlayback* AudioClip_PlayOnChannel(ScriptAudioClip *clip, int chan, int priority, int repeat)
{
    if (chan < NUM_SPEECH_CHANS || chan >= game.GetAudioChannelCount())
        quitprintf("!AudioClip.PlayOnChannel: invalid channel %d, the range is %d - %d",
            chan, NUM_SPEECH_CHANS, game.GetAudioChannelCount() - 1);
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClipDirect(clip, chan, priority, repeat);
    return aplay ? aplay->GetScriptPlayback() : create_empty_script_playback();
}

ScriptAudioPlayback *AudioClip_PlayAsType(ScriptAudioClip *clip, int type, int chan, int priority, int repeat)
{
    if (type <= AUDIOTYPE_SPEECH || static_cast<uint32_t>(type) >= game.audioClipTypes.size())
        quitprintf("!AudioClip.PlayAsType: invalid audio type %d, the range is %u - %u",
            type, AUDIOTYPE_SPEECH + 1, static_cast<uint32_t>(game.audioClipTypes.size() - 1));
    if (chan != SCR_NO_VALUE && (chan < NUM_SPEECH_CHANS || chan >= game.GetAudioChannelCount()))
        quitprintf("!AudioClip.PlayAsType: invalid channel %d, the range is %d - %d",
            chan, NUM_SPEECH_CHANS, game.GetAudioChannelCount() - 1);
    if (chan == SCR_NO_VALUE)
        chan = -1;
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(AudioPlaySetup(clip, type, chan), priority, repeat);
    return aplay ? aplay->GetScriptPlayback() : create_empty_script_playback();
}

inline ScriptAudioChannel *GetChannelFromClip(SoundClip *clip)
{
    if (clip)
    {
        int chan_id = gameaudio.GetChannelIDFromPlayback(clip->GetAudioPlaybackID());
        return chan_id >= 0 && chan_id < MAX_GAME_CHANNELS ? &scrAudioChannel[chan_id] : nullptr;
    }
    return nullptr;
}

// Old-style Play returning AudioChannel
ScriptAudioChannel *AudioClip_Play_AsChan(ScriptAudioClip *clip, int priority, int repeat)
{
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(clip, priority, repeat, 0, false);
    return GetChannelFromClip(aplay.get());
}

// Old-style PlayFrom returning AudioChannel
ScriptAudioChannel* AudioClip_PlayFrom_AsChan(ScriptAudioClip *clip, int position, int priority, int repeat)
{
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(clip, priority, repeat, position, false);
    return GetChannelFromClip(aplay.get());
}

// Old-style PlayQueued returning AudioChannel
ScriptAudioChannel* AudioClip_PlayQueued_AsChan(ScriptAudioClip *clip, int priority, int repeat)
{
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(clip, priority, repeat, 0, true);
    return GetChannelFromClip(aplay.get());
}

// Old-style PlayOnChannel returning AudioChannel
ScriptAudioChannel *AudioClip_PlayOnChannel_AsChan(ScriptAudioClip *clip, int chan, int priority, int repeat)
{
    if (chan < NUM_SPEECH_CHANS || chan >= game.GetAudioChannelCount())
        quitprintf("!AudioClip.PlayOnChannel: invalid channel %d, the range is %d - %d",
            chan, NUM_SPEECH_CHANS, game.GetAudioChannelCount() - 1);
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClipDirect(clip, chan, priority, repeat);
    return GetChannelFromClip(aplay.get());
}

// Old-style PlayAsType returning AudioChannel
ScriptAudioChannel *AudioClip_PlayAsType_AsChan(ScriptAudioClip *clip, int type, int chan, int priority, int repeat)
{
    if (type <= AUDIOTYPE_SPEECH || static_cast<uint32_t>(type) >= game.audioClipTypes.size())
        quitprintf("!AudioClip.PlayAsType: invalid audio type %d, the range is %d - %d",
            type, AUDIOTYPE_SPEECH + 1, static_cast<int>(game.audioClipTypes.size() - 1));
    if (chan != SCR_NO_VALUE && (chan < NUM_SPEECH_CHANS || chan >= game.GetAudioChannelCount()))
        quitprintf("!AudioClip.PlayAsType: invalid channel %d, the range is %d - %d",
            chan, NUM_SPEECH_CHANS, game.GetAudioChannelCount() - 1);
    if (chan == SCR_NO_VALUE)
        chan = -1;
    AudioClip_SetPlayParams(clip, priority, repeat);
    auto aplay = gameaudio.PlayClip(AudioPlaySetup(clip, type, chan), priority, repeat);
    return GetChannelFromClip(aplay.get());
}

int AudioClip_GetProperty(ScriptAudioClip *clip, const char *property)
{
    return get_int_property(game.audioclipProps[clip->id], play.audioclipProps[clip->id], property);
}

const char* AudioClip_GetTextProperty(ScriptAudioClip *clip, const char *property)
{
    return get_text_property_dynamic_string(game.audioclipProps[clip->id], play.audioclipProps[clip->id], property);
}

bool AudioClip_SetProperty(ScriptAudioClip *clip, const char *property, int value)
{
    return set_int_property(play.audioclipProps[clip->id], property, value);
}

bool AudioClip_SetTextProperty(ScriptAudioClip *clip, const char *property, const char *value)
{
    return set_text_property(play.audioclipProps[clip->id], property, value);
}

//=============================================================================
//
// Script API Functions
//
//=============================================================================

#include "ac/dynobj/scriptstring.h"
#include "debug/out.h"
#include "script/script_api.h"
#include "script/script_runtime.h"

ScriptAudioClip *AudioClip_GetByName(const char *name)
{
    return static_cast<ScriptAudioClip*>(ccGetScriptObjectAddress(name, ccDynamicAudioClip.GetType()));
}

RuntimeScriptValue Sc_AudioClip_GetByName(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_OBJ_POBJ(ScriptAudioClip, ccDynamicAudioClip, AudioClip_GetByName, const char);
}

RuntimeScriptValue Sc_AudioClip_GetID(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetID);
}

RuntimeScriptValue Sc_AudioClip_GetScriptName(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(ScriptAudioClip, const char, myScriptStringImpl, AudioClip_GetScriptName);
}

RuntimeScriptValue Sc_AudioClip_GetDefaultPriority(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetDefaultPriority);
}

RuntimeScriptValue Sc_AudioClip_GetDefaultRepeat(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetDefaultRepeat);
}

RuntimeScriptValue Sc_AudioClip_GetDefaultVolume(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetDefaultVolume);
}

// int | ScriptAudioClip *clip
RuntimeScriptValue Sc_AudioClip_GetFileType(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetFileType);
}

// int | ScriptAudioClip *clip
RuntimeScriptValue Sc_AudioClip_GetType(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(ScriptAudioClip, ScriptAudioType, ccDynamicAudioType, AudioClip_GetType);
}

RuntimeScriptValue Sc_AudioClip_GetTypeID(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetTypeID);
}

// int | ScriptAudioClip *clip
RuntimeScriptValue Sc_AudioClip_GetIsAvailable(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(ScriptAudioClip, AudioClip_GetIsAvailable);
}

// void | ScriptAudioClip *clip
RuntimeScriptValue Sc_AudioClip_Stop(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID(ScriptAudioClip, AudioClip_Stop);
}

RuntimeScriptValue Sc_AudioClip_Play(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJAUTO_PINT2(ScriptAudioClip, ScriptAudioPlayback, AudioClip_Play);
}

RuntimeScriptValue Sc_AudioClip_PlayFrom(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJAUTO_PINT3(ScriptAudioClip, ScriptAudioPlayback, AudioClip_PlayFrom);
}

RuntimeScriptValue Sc_AudioClip_PlayQueued(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJAUTO_PINT2(ScriptAudioClip, ScriptAudioPlayback, AudioClip_PlayQueued);
}

RuntimeScriptValue Sc_AudioClip_PlayOnChannel(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJAUTO_PINT3(ScriptAudioClip, ScriptAudioPlayback, AudioClip_PlayOnChannel);
}

RuntimeScriptValue Sc_AudioClip_PlayAsType(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJAUTO_PINT4(ScriptAudioClip, ScriptAudioPlayback, AudioClip_PlayAsType);
}

RuntimeScriptValue Sc_AudioClip_Play_AsChan(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_PINT2(ScriptAudioClip, ScriptAudioChannel, ccDynamicAudioChannel, AudioClip_Play_AsChan);
}

RuntimeScriptValue Sc_AudioClip_PlayFrom_AsChan(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_PINT3(ScriptAudioClip, ScriptAudioChannel, ccDynamicAudioChannel, AudioClip_PlayFrom_AsChan);
}

RuntimeScriptValue Sc_AudioClip_PlayQueued_AsChan(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_PINT2(ScriptAudioClip, ScriptAudioChannel, ccDynamicAudioChannel, AudioClip_PlayQueued_AsChan);
}

RuntimeScriptValue Sc_AudioClip_PlayOnChannel_AsChan(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_PINT3(ScriptAudioClip, ScriptAudioChannel, ccDynamicAudioChannel, AudioClip_PlayOnChannel_AsChan);
}

RuntimeScriptValue Sc_AudioClip_PlayAsType_AsChan(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_PINT4(ScriptAudioClip, ScriptAudioChannel, ccDynamicAudioChannel, AudioClip_PlayAsType_AsChan);
}

RuntimeScriptValue Sc_AudioClip_GetProperty(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT_POBJ(ScriptAudioClip, AudioClip_GetProperty, const char);
}

RuntimeScriptValue Sc_AudioClip_GetTextProperty(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ_POBJ(ScriptAudioClip, const char, myScriptStringImpl, AudioClip_GetTextProperty, const char);
}

RuntimeScriptValue Sc_AudioClip_SetProperty(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_BOOL_POBJ_PINT(ScriptAudioClip, AudioClip_SetProperty, const char);
}

RuntimeScriptValue Sc_AudioClip_SetTextProperty(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_BOOL_POBJ2(ScriptAudioClip, AudioClip_SetTextProperty, const char, const char);
}

void RegisterAudioClipAPI(ScriptAPIVersion base_api)
{
    ScFnRegister audioclip_api[] = {
        // [OBSOLETE] GetByName => GetByScriptName
        { "AudioClip::GetByName",         API_FN_PAIR(AudioClip_GetByName) },
        { "AudioClip::GetByScriptName",   API_FN_PAIR(AudioClip_GetByName) },
        { "AudioClip::Stop^0",            API_FN_PAIR(AudioClip_Stop) },
        { "AudioClip::GetProperty^1",     API_FN_PAIR(AudioClip_GetProperty) },
        { "AudioClip::GetTextProperty^1", API_FN_PAIR(AudioClip_GetTextProperty) },
        { "AudioClip::SetProperty^2",     API_FN_PAIR(AudioClip_SetProperty) },
        { "AudioClip::SetTextProperty^2", API_FN_PAIR(AudioClip_SetTextProperty) },
        { "AudioClip::get_ID",            API_FN_PAIR(AudioClip_GetID) },
        { "AudioClip::get_DefaultPriority", API_FN_PAIR(AudioClip_GetDefaultPriority) },
        { "AudioClip::get_DefaultRepeat", API_FN_PAIR(AudioClip_GetDefaultRepeat) },
        { "AudioClip::get_DefaultVolume", API_FN_PAIR(AudioClip_GetDefaultVolume) },
        { "AudioClip::get_FileType",      API_FN_PAIR(AudioClip_GetFileType) },
        { "AudioClip::get_IsAvailable",   API_FN_PAIR(AudioClip_GetIsAvailable) },
        { "AudioClip::get_ScriptName",    API_FN_PAIR(AudioClip_GetScriptName) },
    };

    ccAddExternalFunctions(audioclip_api);

    if (base_api >= kScriptAPI_v400_35)
    {
        ccAddExternalFunctions({
            { "AudioClip::Play^2",            API_FN_PAIR(AudioClip_Play) },
            { "AudioClip::PlayFrom^3",        API_FN_PAIR(AudioClip_PlayFrom) },
            { "AudioClip::PlayQueued^2",      API_FN_PAIR(AudioClip_PlayQueued) },
            { "AudioClip::PlayOnChannel^3",   API_FN_PAIR(AudioClip_PlayOnChannel) },
            { "AudioClip::PlayAsType^4",      API_FN_PAIR(AudioClip_PlayAsType) },
            { "AudioClip::get_Type",          API_FN_PAIR(AudioClip_GetType) },
            });
    }
    else
    {
        ccAddExternalFunctions({
            { "AudioClip::Play^2",            API_FN_PAIR(AudioClip_Play_AsChan) },
            { "AudioClip::PlayFrom^3",        API_FN_PAIR(AudioClip_PlayFrom_AsChan) },
            { "AudioClip::PlayQueued^2",      API_FN_PAIR(AudioClip_PlayQueued_AsChan) },
            { "AudioClip::PlayOnChannel^3",   API_FN_PAIR(AudioClip_PlayOnChannel_AsChan) },
            { "AudioClip::PlayAsType^4",      API_FN_PAIR(AudioClip_PlayAsType_AsChan) },
            { "AudioClip::get_Type",          API_FN_PAIR(AudioClip_GetTypeID) },
            });
    }
}
