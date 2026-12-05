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
// GameSetupStruct is a contemporary main game data. 
//
//=============================================================================
#ifndef __AGS_CN_AC__GAMESETUPSTRUCT_H
#define __AGS_CN_AC__GAMESETUPSTRUCT_H

#include <vector>
#include "ac/audiocliptype.h"
#include "ac/characterinfo.h" // TODO: constants to separate header
#include "ac/gamesetupstructbase.h"
#include "ac/inventoryiteminfo.h"
#include "ac/mousecursor.h"
#include "ac/dynobj/scriptaudioclip.h"
#include "game/customproperties.h"
#include "game/scripteventtable.h"
#include "game/main_game_file.h" // TODO: constants to separate header or split out reading functions
#include "gui/guidefines.h"


using Common::HGameFileError;
using Common::HError;

// Describes game's audio channel's logical properties
struct AudioChannelInfo
{
    // Audio Type that owns this channel (has it reserved for itself)
    int AudioType = AUDIOTYPE_UNDEFINED;
};


// TODO: split GameSetupStruct into struct used to hold loaded game data, and actual runtime object
struct GameSetupStruct : public GameSetupStructBase
{
    // This array is used only to read data into;
    // font parameters are then put and queried in the fonts module
    // TODO: split into installation params (used only when reading) and runtime params
    std::vector<FontInfo> fonts;
    std::vector<InventoryItemInfo> invinfo;
    std::vector<MouseCursor> mcurs;
    char              lipSyncFrameLetters[MAXLIPSYNCFRAMES][50] = {{ 0 }};
    Common::PropertySchema propSchema;
    std::vector<Common::StringIMap> charProps;
    std::vector<Common::StringIMap> invProps;
    std::vector<AGS::Common::StringIMap> audioclipProps;
    std::vector<AGS::Common::StringIMap> dialogProps;
    std::vector<AGS::Common::StringIMap> guiProps;
    std::vector<AGS::Common::StringIMap> guicontrolProps[AGS::Common::kGUIControlTypeNum];
    // NOTE: although the view names are stored in game data, they are never
    // used, nor registered as script exports; numeric IDs are used to
    // reference views instead.
    std::vector<Common::String> viewNames;
    std::vector<Common::String> invScriptNames; // TODO: move to InventoryItemInfo
    // TODO: move this array out of Game struct, but need to read legacy data
    // into some sort of a temporary container for post-load upgrading.
    std::vector<Common::String> dialogScriptNames;
    char              guid[MAX_GUID_LENGTH] = { 0 };
    char              saveGameFileExtension[MAX_SG_EXT_LENGTH] = { 0 };
    // NOTE: saveGameFolderName is generally used to create game subdirs in common user directories
    Common::String    saveGameFolderName;
    // Existing room numbers
    std::vector<int>  roomNumbers;
    // Saved room names, known during the game compilation;
    // may be used to learn the total number of registered rooms
    std::map<int, Common::String> roomNames;
    std::vector<ScriptAudioClip> audioClips;
    std::vector<AudioClipType> audioClipTypes;
    std::vector<AudioChannelInfo> audioChannels;
    std::vector<int> firstAudioChannelPerType;
    int firstGenericAudioChannel = 0;

    // Extended global game properties
    // Character face direction ratio (y/x)
    float             faceDirectionRatio = 1.f;

    // A dictionary of semi-arbitrary game info properties: title, developer's name, etc
    // Following keys are currently supported:
    // - title - game title;
    // - description - game description;
    // - dev_error_text - custom text to use when the game bails out with error;
    // - dev_name - game developer's name (person or company);
    // - dev_url - game developer's url;
    // - genre - game's genre;
    // - release_date - "dd.MM.yyyy" string;
    // - version - game's version (assumes X.X.X.X string, but may be anything);
    // - text_lang - 'en_US' format string which defines game language;
    Common::StringMap GameInfo;
    // Game text language definition, in the form of locale name ('en', 'en_US' etc)
    Common::String GameTextLanguage;
        
    // TODO: I converted original array of sprite infos to vector here, because
    // statistically in most games sprites go in long continious sequences with minimal
    // gaps, and standard hash-map will have relatively big memory overhead compared.
    // Of course vector will not behave very well if user has created e.g. only
    // sprite #1 and sprite #1000000. For that reason I decided to still limit static
    // sprite count to some reasonable number for the time being. Dynamic sprite IDs are
    // added in sequence, so there won't be any issue with these.
    // There could be other collection types, more optimal for this case. For example,
    // we could use a kind of hash map containing fixed-sized arrays, where size of
    // array is calculated based on key spread factor (sparse list?).
    std::vector<SpriteInfo> SpriteInfos;

    // Tells if the given game sprite is valid
    inline bool IsSpriteValid(int sprnum) const
        { return (sprnum >= 0) && (static_cast<size_t>(sprnum) < SpriteInfos.size()) && SpriteInfos[sprnum].IsValid(); }

    // Returns a cursor index with standard Walk mode, or -1 if there's none
    int GetModeWalk() const { return _roleCursors[kCursorRole_Walk]; }
    // Returns a cursor index with standard Look mode, or -1 if there's none
    int GetModeLook() const { return _roleCursors[kCursorRole_Look]; }
    // Returns a cursor index with standard Interact mode, or -1 if there's none
    int GetModeInteract() const { return _roleCursors[kCursorRole_Interact]; }
    // Returns a cursor index with standard Use Inventory mode, or -1 if there's none
    int GetModeUseInv() const { return _roleCursors[kCursorRole_UseInv]; }
    // Returns a cursor index with standard Pointer mode, or -1 if there's none
    int GetModePointer() const { return _roleCursors[kCursorRole_Pointer]; }
    // Returns a cursor index with standard Wait mode, or -1 if there's none
    int GetModeWait() const { return _roleCursors[kCursorRole_Wait]; }
    // Tells if the given cursor has the specific role
    bool HasCursorRole(int curs, CursorRole role) const { return mcurs[curs].role == role; }

    // Gets total number of audio channels
    int GetAudioChannelCount() const { return audioChannels.size(); }
    // Gets the index of the first audio channel reserved for this audio type,
    // or -1 if none is reserved.
    int GetFirstAudioChannelForType(int type);
    // Gets the index of the first audio channel not reserved to a audio type
    int GetFirstGenericAudioChannel() const { return firstGenericAudioChannel; }

    GameSetupStruct() = default;
    GameSetupStruct(GameSetupStruct &&gss) = default;
    ~GameSetupStruct() = default;

    GameSetupStruct &operator =(GameSetupStruct &&gss) = default;

    void ResolveStandardModes();

    // [IKM] Game struct loading code is moved here from Engine's load_game_file
    // function; for now it is not supposed to be called by Editor; although it
    // is possible that eventually will be.
    //
    // Since reading game data is made in a bit inconvenient way I had to
    // a) divide process into three functions (there's some extra stuff
    // being read between them;
    // b) use a helper struct to pass some arguments
    //

    //--------------------------------------------------------------------
    // Do not call these directly
    //------------------------------
    // Part 1
    void read_savegame_info(Common::Stream *in, GameDataVersion data_ver);
    void read_font_infos(Common::Stream *in, GameDataVersion data_ver);
    HGameFileError read_cursors(Common::Stream *in);
    HError read_interaction_scripts(Common::Stream *in, GameDataVersion data_ver);
    void read_words_dictionary(Common::Stream *in);

    void ReadInvInfo(Common::Stream *in, GameDataVersion data_ver);
    void WriteInvInfo(Common::Stream *out);
    void ReadMouseCursors(Common::Stream *in);
    void WriteMouseCursors(Common::Stream *out);
    //------------------------------
    // Part 2
    void read_characters(Common::Stream *in, GameDataVersion data_ver);
    void read_lipsync(Common::Stream *in, GameDataVersion data_ver);
    // NOTE: Global messages are cut out, but we still have to check them
    // so long as we keep support of loading an older game data
    void skip_messages(Common::Stream *in, const std::array<int, NUM_LEGACY_GLOBALMES> &load_messages, GameDataVersion data_ver);

    void ReadCharacters(Common::Stream *in, GameDataVersion data_ver);
    void WriteCharacters(Common::Stream *out);
    //------------------------------
    // Part 3
    HGameFileError read_customprops(Common::Stream *in, GameDataVersion data_ver);
    HGameFileError read_audio(Common::Stream *in, GameDataVersion data_ver);
    void read_room_names(Common::Stream *in, GameDataVersion data_ver);

    void ReadAudioClips(Common::Stream *in, size_t count);
    //--------------------------------------------------------------------

    void ReadFromSavegame(Common::Stream *in, GameStateSvgVersion svg_ver);
    void WriteForSavegame(Common::Stream *out);

private:
    std::array<int, kNumCursorRoles> _roleCursors = {{ -1, -1, -1, -1, -1, -1, -1, -1 }};
};


#endif // __AGS_CN_AC__GAMESETUPSTRUCT_H
