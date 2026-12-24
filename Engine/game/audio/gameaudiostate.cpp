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
#include "game/audio/gameaudiostate.h"
#include "ac/characterinfo.h"
#include "ac/game.h"
#include "ac/global_audio.h"
#include "debug/debug_log.h"
#include "main/game_run.h"
#include "game/audio/game_audio.h"

extern GameSetupStruct game;
extern CharacterInfo *playerchar;

AGS::Engine::GameAudioState gameaudio(game, play);

namespace AGS
{
namespace Engine
{

GameAudioState::GameAudioState(const GameSetupStruct &game, GamePlayState &play)
    : _game(game)
    , _play(play)
{
    Init();
}

void GameAudioState::Init()
{
    RemoveAllPlaybacks();

    _chanIDToPlaybackID.fill(-1);
    _activePlaysPerType.resize(_game.audioClipTypes.size());
}

const std::vector<std::shared_ptr<SoundClip>> &GameAudioState::GetActivePlays()
{
    return _activePlays;
}

const std::vector<std::shared_ptr<SoundClip>> &GameAudioState::GetActivePlaysForType(int type_id)
{
    if (type_id >= 0 && static_cast<uint32_t>(type_id) < _activePlaysPerType.size())
        return _activePlaysPerType[type_id];
    return _activePlays;
}

const std::unordered_map<int, CrossfadeState> &GameAudioState::GetCrossfades()
{
    return _crossfades;
}

const std::vector<std::shared_ptr<SoundClip>> &GameAudioState::GetQueue()
{
    return _audioQueue;
}

int GameAudioState::GetPlaybackIDFromChan(int index)
{
    return (index >= 0 && static_cast<uint32_t>(index) < _channels.size()) ?
        _chanIDToPlaybackID[index] : -1;
}

int GameAudioState::GetChannelIDFromPlayback(int index)
{
    return (_playbackIDToRef.count(index) > 0) ?
        _playbackIDToRef[index].ChannelID : -1;
}

std::shared_ptr<SoundClip> GameAudioState::PlayClip(const ScriptAudioClip *clip, int priority, int repeat, int start_pos, bool do_queue)
{
    return PlayClip(AudioPlaySetup(clip, clip->type), priority, repeat, start_pos, do_queue);
}

std::shared_ptr<SoundClip> GameAudioState::PlayClip(const AudioPlaySetup &aplay, int priority, int repeat, int start_pos, bool do_queue)
{
    assert(aplay.Clip);
    assert(aplay.AudioType != AUDIOTYPE_UNDEFINED);

    const ScriptAudioClip *clip = aplay.Clip;

    if (!do_queue)
        RemovePlaybacksOfTypeFromQueue(aplay.AudioType);

    if (priority == SCR_NO_VALUE)
        priority = clip->defaultPriority;
    if (repeat == SCR_NO_VALUE)
        repeat = clip->defaultRepeat;

    int channel = aplay.AudioChannel;
    if (channel < 0)
        channel = FindAudioChannelForPlay(aplay, priority, !do_queue, do_queue);
    if (channel < 0)
    {
        if (do_queue)
            return QueueClip(aplay, priority, repeat, start_pos);

        debug_script_log("AudioClip.Play: no channels available to interrupt PRI:%d TYPE:%d", priority, aplay.AudioType);
        return nullptr;
    }

    // Remove old clip (if there's one on this channel), or crossfade it out
    StopOrFadeOutChannel(channel);
    // Start the new sound
    auto soundfx = PlayClipDirect(AudioPlaySetup(aplay.Clip, aplay.AudioType, channel, aplay.AudioPlaybackID), priority, repeat != 0, start_pos);
    // Optionally do crossfade-in for the new clip (if it's run)
    if (soundfx)
        StartFadeInChannel(channel);
    return soundfx;
}

std::shared_ptr<SoundClip> GameAudioState::PlayClipByIndex(int clip_index)
{
    if ((clip_index >= 0) && ((size_t)clip_index < _game.audioClips.size()))
        return PlayClip(&_game.audioClips[clip_index], SCR_NO_VALUE, SCR_NO_VALUE);
    else 
        return nullptr;
}

std::shared_ptr<SoundClip> GameAudioState::PlayClipDirect(const ScriptAudioClip *clip, int channel, int priority, bool repeat, int start_pos, std::unique_ptr<SoundClip> &&soundfx)
{
    return PlayClipDirect(AudioPlaySetup(clip, clip ? clip->type : AUDIOTYPE_UNDEFINED, channel), priority, repeat, start_pos, std::move(soundfx));
}

std::shared_ptr<SoundClip> GameAudioState::PlayClipDirect(const AudioPlaySetup &aplay, int priority, bool repeat, int start_pos, std::unique_ptr<SoundClip> &&soundfx)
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

    if (!soundfx->PlayFrom(start_pos))
    {
        debug_script_log("AudioClip.Play: failed to play sound file");
        return nullptr;
    }

    soundfx->SetPriority(priority);
    AdjustVolumeBeforePlay(soundfx.get());
    // There's a special case in this function, where we do not have a specified channel.
    // In practice this is currently used when restoring a fading-out playback.
    if (aplay.AudioChannel >= 0)
        return AddPlaybackToChannel(std::move(soundfx), aplay.AudioChannel, aplay.AudioPlaybackID);
    else
        return AddPlayback(std::move(soundfx), aplay.AudioPlaybackID);
}

void GameAudioState::RemovePlayback(int playback_id)
{
    if (_playbacks.IsInUse(playback_id))
    {
        RemovePlaybackActivesAndQueue(playback_id);
        _crossfades.erase(playback_id);
        _playbackIDToRef.erase(playback_id);
        _playbacks.Free(playback_id);
    }
}

void GameAudioState::RemovePlaybackOnChannel(int chan_id)
{
    if (_channels[chan_id])
    {
        RemovePlayback(_channels[chan_id]->GetAudioPlaybackID());
        _channels[chan_id].reset();
    }
}

void GameAudioState::RemovePlaybackActivesAndQueue(int playback_id)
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

void GameAudioState::RemoveAllPlaybacks()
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

void GameAudioState::RemoveAllPlaybacksOfType(int audio_type)
{
    if (audio_type >= 0 && static_cast<uint32_t>(audio_type) < game.audioClipTypes.size())
    {
        std::vector<int> rem_plays;
        for (const auto &aplay : _playbacks)
        {
            if (aplay->GetSourceAudioType() == audio_type)
                rem_plays.push_back(aplay->GetAudioPlaybackID());
        }
        for (const auto &rem : rem_plays)
        {
            RemovePlayback(rem);
        }
    }
}

bool GameAudioState::StopFadePlayback(int playback_id)
{
    auto soundfx = GetPlayback(playback_id);
    if (!soundfx)
        return false;

    int atype = soundfx->GetSourceAudioType();
    if (atype > 0 && static_cast<uint32_t>(atype) < _game.audioClipTypes.size())
    {
        int cf_step = _game.audioClipTypes[soundfx->GetSourceAudioType()].CrossfadeSpeed;
        // Don't crossfade if skipping a cutscene
        if ((_play.fast_forward == 0) && (cf_step > 0))
        {
            StartCrossfadeOut(soundfx->GetAudioPlaybackID(), cf_step, true);
            return true;
        }
    }

    // If crossfade was not started, then simply remove this playback and free the channel
    RemovePlayback(soundfx->GetAudioPlaybackID());
    return false;
}

void GameAudioState::StopFadeAllPlaybacks()
{
    RemoveQueue();
}

void GameAudioState::StopFadeAllPlaybacksOfType(int audio_type)
{
    if (audio_type >= 0 && static_cast<uint32_t>(audio_type) < game.audioClipTypes.size())
    {
        RemovePlaybacksOfTypeFromQueue(audio_type);

        std::vector<int> rem_plays;
        for (const auto &aplay : _activePlaysPerType[audio_type])
        {
            rem_plays.push_back(aplay->GetAudioPlaybackID());
        }
        for (const auto &rem : rem_plays)
        {
            StopFadePlayback(rem);
        }
    }
}

void GameAudioState::ApplyVolumeDropIfVoiceOver(int audio_type)
{
    ApplyVolumeDropModifier(audio_type, play.speech_has_voice);
}

void GameAudioState::CancelSuppressedAudioUpdate()
{
    _suppressedAudioUpdateScheduled = false;
}

void GameAudioState::PostponeSuppressedAudioUpdate(std::chrono::milliseconds duration)
{
    if (!_suppressedAudioUpdateScheduled)
        return;
    _suppressedAudioUpdateAt += duration;
}

void GameAudioState::ScheduleSuppressedAudioUpdate(const Clock::time_point &at)
{
    _suppressedAudioUpdateScheduled = true;
    _suppressedAudioUpdateAt = at;
}

void GameAudioState::Update()
{
    // Sync logical game channels with the audio backend
    // NOTE: we update twice, first time here - because we need to know
    // which clips are still playing before updating the sound transitions
    // and queues, then second time later - because we need to apply any
    // changes to channels / parameters.
    // TODO: investigate options for optimizing this.
    SyncAudioPlayback();

    ProcessSuppressedAudioUpdate();

    UpdatePlaybackState();

    if (get_loop_counter() % 5 == 0) // TODO: investigate why we do this each 5 frames?
    {
        UpdateDirectionalVolume();
    }

    // Sync logical game channels with the audio backend again
    SyncAudioPlayback();
}

void GameAudioState::UpdateCurrentState(int audio_type)
{
    UpdatePlaybackVolumeFactor(audio_type);
    UpdateDirectionalVolume(audio_type);
}

void GameAudioState::UpdateSyncPlaybackOnly()
{
    SyncAudioPlayback();
}

void GameAudioState::AdjustVolumeBeforePlay(SoundClip *soundfx)
{
    // Mute the audio clip if fast-forwarding the cutscene
    if (_play.fast_forward) 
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
            && (_game.audioClipTypes[soundfx->GetSourceAudioType()].ReservedChannels != 1))
        {
            soundfx->SetVolume(0);
        }
    }

    // Apply dynamic audio type's volume
    // CHECKME: there is a confusing logic in sound clip classes, that they do not use
    // any modifiers when begin playing, therefore we must apply this only after
    // playback was started.
    if (!_play.fast_forward)
        soundfx->SetVolumeFactor(_play.dynamic_audio_type_volumes[soundfx->GetSourceAudioType()]);
}

int GameAudioState::FindAudioChannelForPlay(const AudioPlaySetup &aplay, int priority, bool override_equal_priority,
    bool for_queue)
{
    if (!override_equal_priority)
        priority--;

    int start_chan = _game.GetFirstGenericAudioChannel();
    int end_chan = _game.GetAudioChannelCount();
    int min_priority = INT32_MAX;
    int min_play_order = INT32_MAX;
    int priority_chan = -1;

    // If this type have reached the limit of its max playbacks,
    // then we must replace at least one of its own playbacks
    const bool replace_same_type = !for_queue
        && ((_game.audioClipTypes[aplay.AudioType].MaxPlaybacks > 0)
            && static_cast<uint32_t>(_game.audioClipTypes[aplay.AudioType].MaxPlaybacks) <= GetActivePlaysForType(aplay.AudioType).size());
    const auto frames_per_second = get_game_speed();

    if (_game.audioClipTypes[aplay.AudioType].ReservedChannels > 0)
    {
        start_chan = 0;
        for (int i = 0; i < aplay.AudioType; i++)
        {
            start_chan += _game.audioClipTypes[i].ReservedChannels;
        }
        end_chan = std::min(_game.GetAudioChannelCount(),
            start_chan + _game.audioClipTypes[aplay.AudioType].ReservedChannels);
    }

    for (int i = start_chan; i < end_chan; i++)
    {
        auto ch = GetAtChannelIfPlaying(i);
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

int GameAudioState::GetVolumeFactorForDistance(const Point &listener_pos, int emitter_x, int emitter_y, int max_dist)
{
    int distx = listener_pos.X - emitter_x;
    int disty = listener_pos.Y - emitter_y;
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

std::shared_ptr<SoundClip> GameAudioState::AddPlayback(std::unique_ptr<SoundClip> &&clip, int playback_id)
{
    std::shared_ptr<SoundClip> clip_shptr(clip.release());
    if (playback_id < 0)
        playback_id = _playbacks.Add(clip_shptr);
    else
        _playbacks.Set(clip_shptr, playback_id);
    clip_shptr->SetPlaybackID(playback_id);
    return clip_shptr;
}

std::shared_ptr<SoundClip> GameAudioState::AddPlaybackToChannel(std::unique_ptr<SoundClip> &&clip, int chan_id, int playback_id)
{
    auto clip_shptr = AddPlayback(std::move(clip), playback_id);
    SetPlaybackToChannel(clip_shptr, chan_id);
    return clip_shptr;
}

std::shared_ptr<SoundClip> GameAudioState::AddPlaybackToQueue(std::unique_ptr<SoundClip> &&clip, int playback_id)
{
    auto clip_shptr = AddPlayback(std::move(clip), playback_id);
    _audioQueue.push_back(clip_shptr);
    return clip_shptr;
}

// Make playback active and place it on a channel
void GameAudioState::SetPlaybackToChannel(std::shared_ptr<SoundClip> &clip, int chan_id)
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
    SetPlaybackOnChannel(chan_id, clip);
}

void GameAudioState::MoveQueuedPlaybackToChannel(size_t queue_index, int chan_id)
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

std::shared_ptr<SoundClip> GameAudioState::GetPlayback(int playback_id)
{
    return _playbacks.IsInUse(playback_id) ? _playbacks[playback_id] : nullptr;
}

std::shared_ptr<SoundClip> GameAudioState::GetAtChannel(int index)
{
    return (index >= 0 && static_cast<uint32_t>(index) < _channels.size()) ? _channels[index] : nullptr;
}

std::shared_ptr<SoundClip> GameAudioState::GetAtChannelIfPlaying(int index)
{
    auto clip = GetAtChannel(index);
    return (clip != nullptr && clip->IsReady()) ? clip : nullptr;
}

void GameAudioState::SetPlaybackOnChannel(int index, std::shared_ptr<SoundClip> &clip)
{
    if ((clip != nullptr) && (_channels[index]))
        Debug::Printf(kDbgMsg_Warn, "WARNING: channel %d - clip overwritten", index);

    _channels[index] = clip;
    _playbackIDToRef[clip->GetAudioPlaybackID()].ChannelID = index;
    _chanIDToPlaybackID[index] = clip->GetAudioPlaybackID();
}

bool GameAudioState::StartFadeInChannel(int chan_id)
{
    if (ChannelHasClip(chan_id))
    {
        auto soundfx = GetAtChannel(chan_id);
        int atype = soundfx->GetSourceAudioType();
        if (atype > 0 && static_cast<uint32_t>(atype) < _game.audioClipTypes.size())
        {
            int cf_step = _game.audioClipTypes[atype].CrossfadeSpeed;
            if (cf_step > 0)
            {
                StartCrossfadeIn(soundfx->GetAudioPlaybackID(), soundfx->GetVolume(), cf_step);
                return true;
            }
        }
    }
    return false;
}

bool GameAudioState::StopOrFadeOutChannel(int chan_id)
{
    if (ChannelHasClip(chan_id))
    {
        return StopFadePlayback(GetPlaybackIDFromChan(chan_id));
    }
    return false;
}

void GameAudioState::StartCrossfadeIn(int playback_id, int target_volume, int step)
{
    // Only start crossfade-in if it is already active and on channel
    if (IsPlaybackActive(playback_id))
    {
        auto aplay = _playbacks[playback_id];
        aplay->SetVolume(0); // always begin with zero volume
        _crossfades[playback_id] = CrossfadeState(aplay, target_volume, step);
    }
}

void GameAudioState::StartCrossfadeOut(int playback_id, int step, bool remove_if_inactive)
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

std::shared_ptr<SoundClip> GameAudioState::QueueClip(const AudioPlaySetup &aplay, int priority, int repeat, int start_pos)
{
    auto soundfx = load_sound_clip(aplay, (repeat != 0));
    if (soundfx)
    {
        soundfx->SetPriority(priority);
        soundfx->Seek(start_pos);
        return AddPlaybackToQueue(std::move(soundfx));
    }
    else
    {
        debug_script_warn("Can't queue playback: failed to load clip %s", aplay.Clip->scriptName.GetCStr());
        return nullptr;
    }
}

void GameAudioState::RemoveQueue()
{
    while (_audioQueue.size() > 0)
    {
        RemovePlayback(_audioQueue.back()->GetAudioPlaybackID());
    }
}

void GameAudioState::RemovePlaybacksOfTypeFromQueue(int audio_type)
{
    for (size_t i = 0; i < _audioQueue.size();)
    {
        auto soundfx = _audioQueue[i];
        if (soundfx->GetSourceAudioType() == audio_type)
        {
            RemovePlayback(soundfx->GetAudioPlaybackID());
        }
        else
        {
            i++;
        }
    }
}

void GameAudioState::ApplyVolumeDropModifier(int audio_type, bool apply_drop)
{
    if (audio_type == AUDIOTYPE_UNDEFINED)
    {
        for (uint32_t i = 0; i < _game.audioClipTypes.size(); ++i)
        {
            _play.dynamic_audio_type_volumes[i] = apply_drop
                ? _game.audioClipTypes[i].Volume * _game.audioClipTypes[i].SpeechVolumeFactor / 100
                : _game.audioClipTypes[i].Volume;
        }
    }
    else
    {
        _play.dynamic_audio_type_volumes[audio_type] = apply_drop
            ? _game.audioClipTypes[audio_type].Volume * _game.audioClipTypes[audio_type].SpeechVolumeFactor / 100
            : _game.audioClipTypes[audio_type].Volume;
    }


    // Update all active playbacks
    UpdatePlaybackVolumeFactor(audio_type);
}

void GameAudioState::UpdatePlaybackVolumeFactor(int audio_type)
{
    for (int i = NUM_SPEECH_CHANS; i < _game.GetAudioChannelCount(); i++)
    {
        auto ch = GetAtChannelIfPlaying(i);
        if (ch && ch->GetSourceClipID() >= 0)
        {
            if ((audio_type == AUDIOTYPE_UNDEFINED) || (ch->GetSourceAudioType() == audio_type))
                ch->SetVolumeFactor(_play.dynamic_audio_type_volumes[ch->GetSourceAudioType()]);
        }
    }

    for (auto &soundfx : _audioQueue)
    {
        if ((audio_type == AUDIOTYPE_UNDEFINED) || (soundfx->GetSourceAudioType() == audio_type))
            soundfx->SetVolumeFactor(play.dynamic_audio_type_volumes[soundfx->GetSourceAudioType()]);
    }
}

void GameAudioState::ProcessSuppressedAudioUpdate()
{
    if (!_suppressedAudioUpdateScheduled) { return; }
    if (_suppressedAudioUpdateAt > Clock::now()) { return; }
    _suppressedAudioUpdateScheduled = false;
    ApplyVolumeDropModifier(AUDIOTYPE_UNDEFINED, false);
}

void GameAudioState::SyncAudioPlayback()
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
        RemovePlayback(rem);
    }
}

void GameAudioState::UpdateDirectionalVolume(int audio_type)
{
    for (int chnum = NUM_SPEECH_CHANS; chnum < _game.GetAudioChannelCount(); chnum++)
    {
        auto ch = GetAtChannelIfPlaying(chnum);
        if ((ch != nullptr) && (ch->GetEmitterPosition().X >= 0)
            && ((audio_type == AUDIOTYPE_UNDEFINED) || (ch->GetSourceAudioType() == audio_type)))
        {
            ch->ApplyDirectionalModifier(
                // TODO: get playerchar either through a pointer member saved in class,
                // or as a parameter to this function
                GetVolumeFactorForDistance(
                    Point(playerchar->x, playerchar->y),
                    ch->GetEmitterPosition().X,
                    ch->GetEmitterPosition().Y,
                    ch->GetEmitterMaxDistance()));
        }
    }
}

void GameAudioState::UpdatePlaybackState()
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
            RemovePlayback(playback_id);
        else
            _crossfades.erase(playback_id);
    }

    ///////////////////////////////////////////////////////////////////////////
    // Do audio queue
    const auto &audio_queue = GetQueue();
    if (!audio_queue.empty())
    {
        for (size_t i = 0; i < audio_queue.size(); ++i)
        {
            const ScriptAudioClip *clip = &_game.audioClips[audio_queue[i]->GetSourceClipID()];
            int channel = FindAudioChannelForPlay(AudioPlaySetup(clip), clip->defaultPriority, false, true);
            if (channel >= 0)
            {
                // In case of starting a queued playback we dont crossfade-out the previous clip;
                // currently the queue logic replaces the clip only after the previous one ends.
                RemovePlaybackOnChannel(channel);
                AdjustVolumeBeforePlay(audio_queue[i].get());
                MoveQueuedPlaybackToChannel(i, channel);
                // Optionally start crossfade for new clip
                StartFadeInChannel(channel);
            }
        }
    }

    ///////////////////////////////////////////////////////////////////////////
    // Do non-blocking voice speech
    // NOTE: there's only one speech channel, therefore it's either blocking
    // or non-blocking at any given time. If it's changed, we'd need to keep
    // record of every channel, or keep a count of active channels.
    if (_play.IsNonBlockingVoiceSpeech())
    {
        if (!ChannelIsPlaying(SCHAN_SPEECH))
        {
            stop_voice_nonblocking();
        }
    }
}

} // namespace Engine
} // namespace AGS
