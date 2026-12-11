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
#include "ac/audiocliptype.h"
#include "ac/gamesetupstruct.h"
#include "ac/dynobj/scriptaudioclip.h"
#include "data/data_helpers.h"
#include "util/string_utils.h"

using namespace AGS::Common;

int GameSetupStruct::GetFirstAudioChannelForType(int type)
{
    if (type >= 0 && static_cast<uint32_t>(type) < audioClipTypes.size())
        return firstAudioChannelPerType[type];
    return firstGenericAudioChannel;
}

void GameSetupStruct::ResolveStandardModes()
{
    for (int role = 0; role < kNumCursorRoles; ++role)
    {
        for (int i = 0; i < numcursors; ++i)
        {
            if (mcurs[i].role == role)
            {
                _roleCursors[role] = i;
                break;
            }
        }
    }
}

//-----------------------------------------------------------------------------
// Reading Part 1

void GameSetupStruct::read_savegame_info(Common::Stream *in, GameDataVersion data_ver)
{
        StrUtil::ReadCStrCount(guid, in, MAX_GUID_LENGTH);
        StrUtil::ReadCStrCount(saveGameFileExtension, in, MAX_SG_EXT_LENGTH);
        saveGameFolderName.ReadCount(in, LEGACY_MAX_SG_FOLDER_LEN);
}

void GameSetupStruct::read_font_infos(Common::Stream *in, GameDataVersion data_ver)
{
    fonts.resize(numfonts);
    for (int i = 0; i < numfonts; ++i)
    {
        fonts[i].FontID = i;
        uint32_t flags = in->ReadInt32();
        fonts[i].Size = in->ReadInt32();
        fonts[i].Outline = in->ReadInt32();
        fonts[i].YOffset = in->ReadInt32();
        fonts[i].LineSpacing = std::max(0, in->ReadInt32());
        fonts[i].SetFlags(flags);
    }
}

void GameSetupStruct::ReadInvInfo(Stream *in, GameDataVersion data_ver)
{
    invinfo.resize(numinvitems);
    for (int i = 0; i < numinvitems; ++i)
    {
        invinfo[i].ReadFromFile(in, data_ver);
    }
}

void GameSetupStruct::WriteInvInfo(Stream *out)
{
    for (int i = 0; i < numinvitems; ++i)
    {
        invinfo[i].WriteToFile(out);
    }
}

HGameFileError GameSetupStruct::read_cursors(Common::Stream *in)
{
    mcurs.resize(numcursors);
    ReadMouseCursors(in);
    return HGameFileError::None();
}

HError GameSetupStruct::read_interaction_scripts(Common::Stream *in, GameDataVersion data_ver)
{
    chars.resize(numcharacters); // safety precaution, because chars may be read later
    HError err;
    for (size_t i = 0; i < (size_t)numcharacters; ++i)
    {
        err = chars[i].interactions.Read_v361(in);
        if (!err)
            return err;
    }
    // NOTE: inventory item events are loaded starting from index 1, because index 0 is an unused item
    invinfo.resize(numinvitems); // safety precaution
    for (size_t i = 1; i < (size_t)numinvitems; ++i)
    {
        err = invinfo[i].interactions.Read_v361(in);
        if (!err)
            return err;
    }
    return HError::None();
}

void GameSetupStruct::read_words_dictionary(Common::Stream *in)
{
    dict.reset(new WordsDictionary());
    dict->ReadFromFile(in);
}

void GameSetupStruct::ReadMouseCursors(Stream *in)
{
    for (int i = 0; i < numcursors; ++i)
    {
        mcurs[i].ReadFromFile(in);
    }
}

void GameSetupStruct::WriteMouseCursors(Stream *out)
{
    for (int i = 0; i < numcursors; ++i)
    {
        mcurs[i].WriteToFile(out);
    }
}

//-----------------------------------------------------------------------------
// Reading Part 2

void GameSetupStruct::read_characters(Common::Stream *in, GameDataVersion data_ver)
{
    chars.resize(numcharacters);
    ReadCharacters(in, data_ver);
}

void GameSetupStruct::read_lipsync(Common::Stream *in, GameDataVersion data_ver)
{
    in->ReadArray(&lipSyncFrameLetters[0][0], MAXLIPSYNCFRAMES, 50);
}

void GameSetupStruct::skip_messages(Common::Stream *in,
    const std::array<int, NUM_LEGACY_GLOBALMES> &load_messages, GameDataVersion data_ver)
{
    for (int i = 0; i < NUM_LEGACY_GLOBALMES; ++i)
    {
        if (!load_messages[i])
            continue;
        SkipStringDecrypt(in);
    }
}

void GameSetupStruct::ReadCharacters(Stream *in, GameDataVersion data_ver)
{
    for (int i = 0; i < numcharacters; ++i)
    {
        chars[i].ReadFromFile(in, data_ver);
    }
}

void GameSetupStruct::WriteCharacters(Stream *out)
{
    for (int i = 0; i < numcharacters; ++i)
    {
        chars[i].WriteToFile(out);
    }
}

//-----------------------------------------------------------------------------
// Reading Part 3

HGameFileError GameSetupStruct::read_customprops(Common::Stream *in, GameDataVersion data_ver)
{
    if (Properties::ReadSchema(propSchema, in) != kPropertyErr_NoError)
        return new MainGameFileError(kMGFErr_InvalidPropertySchema);

    int errors = 0;

    charProps.resize(numcharacters);
    for (int i = 0; i < numcharacters; ++i)
    {
        errors += Properties::ReadValues(charProps[i], in);
    }
    invProps.resize(numinvitems);
    for (int i = 0; i < numinvitems; ++i)
    {
        errors += Properties::ReadValues(invProps[i], in);
    }

    if (errors > 0)
        return new MainGameFileError(kMGFErr_InvalidPropertyValues);

    viewNames.resize(numviews);
    for (int i = 0; i < numviews; ++i)
        viewNames[i] = String::FromStream(in);

    invScriptNames.resize(numinvitems);
    for (int i = 0; i < numinvitems; ++i)
        invScriptNames[i] = String::FromStream(in);

    dialogScriptNames.resize(numdialog);
    for (int i = 0; i < numdialog; ++i)
        dialogScriptNames[i] = String::FromStream(in);
    return HGameFileError::None();
}

HGameFileError GameSetupStruct::read_audio(Common::Stream *in, GameDataVersion data_ver)
{
    size_t audiotype_count = in->ReadInt32();
    audioClipTypes.resize(audiotype_count);
    for (size_t i = 0; i < audiotype_count; ++i)
    {
        audioClipTypes[i].ReadFromFile(in);
    }

    size_t audioclip_count = in->ReadInt32();
    audioClips.resize(audioclip_count);
    ReadAudioClips(in, audioclip_count);

    in->ReadInt32(); // [DEPRECATED]

    // Set number of game channels corresponding to the loaded game version
    audioChannels.resize(MAX_GAME_CHANNELS);
    // Calculate reserved channel counts
    int reserved_chans = 0;
    firstAudioChannelPerType.resize(audioClipTypes.size(), -1);
    for (size_t t = 0; t < audioClipTypes.size(); ++t)
    {
        if (audioClipTypes[t].ReservedChannels > 0)
        {
            firstAudioChannelPerType[t] = reserved_chans;
            for (int r = 0; r < audioClipTypes[t].ReservedChannels; ++r)
                audioChannels[reserved_chans].AudioType = t;
            reserved_chans += audioClipTypes[t].ReservedChannels;
        }
    }
    firstGenericAudioChannel = reserved_chans;

    return HGameFileError::None();
}

void GameSetupStruct::read_room_names(Stream *in, GameDataVersion data_ver)
{
    if ((data_ver >= kGameVersion_400_13) ||
        (options[OPT_DEBUGMODE] != 0))
    {
        uint32_t room_count = in->ReadInt32();
        roomNumbers.resize(room_count);
        for (uint32_t i = 0; i < room_count; ++i)
        {
            int room_number = in->ReadInt32();
            String room_name = String::FromStream(in);
            roomNumbers[i] = room_number;
            roomNames.insert(std::make_pair(room_number, room_name));
        }
    }
}

void GameSetupStruct::ReadAudioClips(Common::Stream *in, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        audioClips[i].ReadFromFile(in);
    }
}

void GameSetupStruct::ReadFromSavegame(Stream *in, GameStateSvgVersion svg_ver)
{
    // of GameSetupStruct
    in->ReadArrayOfInt32(options, OPT_HIGHESTOPTION_321 + 1);
    options[OPT_LIPSYNCTEXT] = in->ReadInt32();
    // of GameSetupStructBase
    playercharacter = in->ReadInt32();
    dialog_bullet = in->ReadInt32();
    // legacy uint16 values of a inv cursor hotdot and cross colors
    inv_hot_color = RemapFromLegacyColourNumber(*this, in->ReadInt16());
    inv_hot_cross_color = RemapFromLegacyColourNumber(*this, in->ReadInt16());
    inv_hot_sprite = in->ReadInt32();
    default_lipsync_frame = in->ReadInt32();
    if (svg_ver >= kGSSvgVersion_400_27)
    {
        inv_hot_color = in->ReadInt32();
        inv_hot_cross_color = in->ReadInt32();
        in->ReadInt32(); // reserved
        in->ReadInt32();
    }
}

void GameSetupStruct::WriteForSavegame(Stream *out)
{
    // of GameSetupStruct
    out->WriteArrayOfInt32(options, OPT_HIGHESTOPTION_321 + 1);
    out->WriteInt32(options[OPT_LIPSYNCTEXT]);
    // of GameSetupStructBase
    out->WriteInt32(playercharacter);
    out->WriteInt32(dialog_bullet);
    out->WriteInt16(0); // [DEPRECATED] uint16 value of a inv cursor hotdot color
    out->WriteInt16(0); // [DEPRECATED] uint16 value of a inv cursor hot cross color
    out->WriteInt32(inv_hot_sprite);
    out->WriteInt32(default_lipsync_frame);
    // kGSSvgVersion_400_27
    out->WriteInt32(inv_hot_color);
    out->WriteInt32(inv_hot_cross_color);
    out->WriteInt32(0);
    out->WriteInt32(0);
}
