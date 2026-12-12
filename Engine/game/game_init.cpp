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
#include <array>
#include <vector>
#include "ac/character.h"
#include "ac/dialog.h"
#include "ac/display.h"
#include "ac/draw.h"
#include "ac/file.h"
#include "ac/game.h"
#include "ac/gamesetup.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/gui.h"
#include "ac/lipsync.h"
#include "ac/movelist.h"
#include "ac/parser.h"
#include "ac/speech.h"
#include "ac/spritecache.h"
#include "ac/view.h"
#include "ac/dynobj/all_dynamicclasses.h"
#include "ac/dynobj/all_scriptclasses.h"
#include "ac/dynobj/dynobj_manager.h"
#include "data/assetmanager.h"
#include "debug/debug_log.h"
#include "debug/out.h"
#include "font/agsfontrenderer.h"
#include "font/fonts.h"
#include "game/game_init.h"
#include "gfx/bitmap.h"
#include "gfx/ddb.h"
#include "gui/guilabel.h"
#include "gui/guiinv.h"
#include "media/audio/audio_system.h"
#include "platform/base/agsplatformdriver.h"
#include "plugin/plugin_engine.h"
#include "script/cc_common.h"
#include "script/exports.h"
#include "script/script.h"
#include "script/script_runtime.h"
#include "util/memory_compat.h"
#include "util/path.h"
#include "util/string_compat.h"
#include "util/string_utils.h"

using namespace Common;
using namespace Engine;

extern bool logScriptRTTI;

extern ScriptSystem scsystem;
extern std::vector<ViewStruct> views;
extern SpriteCache spriteset;

extern CCCharacter ccDynamicCharacter;
extern CCHotspot ccDynamicHotspot;
extern CCRegion ccDynamicRegion;
extern CCWalkableArea ccDynamicWalkarea;
extern CCWalkbehind ccDynamicWalkbehind;
extern CCInventory ccDynamicInv;
extern CCGUI ccDynamicGUI;
extern CCTextWindowGUI ccDynamicTextWindowGUI;
extern CCObject ccDynamicObject;
extern CCDialog ccDynamicDialog;
extern CCAudioChannel ccDynamicAudio;
extern CCAudioClip ccDynamicAudioClip;
extern CCGUIButton ccDynamicGUIButton;
extern CCGUIInvWindow ccDynamicGUIInvWindow;
extern CCGUILabel ccDynamicGUILabel;
extern CCGUIListBox ccDynamicGUIListBox;
extern CCGUISlider ccDynamicGUISlider;
extern CCGUITextBox ccDynamicGUITextBox;

extern ScriptObject scrObj[MAX_ROOM_OBJECTS];
extern std::vector<ScriptGUI> scrGui;
extern ScriptHotspot scrHotspot[MAX_ROOM_HOTSPOTS];
extern ScriptRegion scrRegion[MAX_ROOM_REGIONS];
extern ScriptWalkableArea scrWalkarea[MAX_WALK_AREAS];
extern ScriptWalkbehind scrWalkbehind[MAX_WALK_BEHINDS];
extern std::vector<ScriptInvItem> scrInv;
extern ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];

// Lipsync
extern std::vector<SpeechLipSyncLine> splipsync;
extern int numLipLines, curLipLine, curLipLinePhoneme;

extern AGSCCStaticObject GlobalStaticManager;
CCStaticArray StaticHandlesArray;
// Static arrays of managed handles for individual game objects
std::vector<int> StaticCharacterArray;
std::vector<int> StaticObjectArray;
std::vector<int> StaticGUIArray;
std::vector<int> StaticHotspotArray;
std::vector<int> StaticRegionArray;
std::vector<int> StaticWalkareaArray;
std::vector<int> StaticWalkbehindArray;
std::vector<int> StaticInventoryArray;
std::vector<int> StaticDialogArray;
std::vector<int> StaticAudioClipArray;
std::vector<std::vector<int>> StaticGUIControlsHandles;


namespace AGS
{
namespace Engine
{

String GetGameInitErrorText(GameInitErrorType err)
{
    switch (err)
    {
    case kGameInitErr_NoError:
        return "No error.";
    case kGameInitErr_UnknownDataVersion:
        return "Unknown game data version";
    case kGameInitErr_NoFonts:
        return "No fonts specified to be used in this game.";
    case kGameInitErr_EntityInitFail:
        return "Failed to initialize game entities.";
    case kGameInitErr_PluginNameInvalid:
        return "Plugin name is invalid.";
    case kGameInitErr_ScriptInitFailed:
        return "Failed to initialize runtime scripts.";
    }
    return "Unknown error.";
}

// Initializes audio channels and clips and registers them in the script system
void InitAndRegisterAudioObjects(GameSetupStruct &game)
{
    for (int i = 0; i < game.numCompatGameChannels; ++i)
    {
        scrAudioChannel[i].id = i;
        ccRegisterPersistentObject(&scrAudioChannel[i], &ccDynamicAudio); // add internal ref
    }

    StaticAudioClipArray.resize(game.audioClips.size());
    for (size_t i = 0; i < game.audioClips.size(); ++i)
    {
        // Note that as of 3.5.0 data format the clip IDs are still restricted
        // to actual item index in array, so we don't make any difference
        // between game versions, for now.
        game.audioClips[i].id = i;
        int handle = ccRegisterPersistentObject(&game.audioClips[i], &ccDynamicAudioClip); // add internal ref
        StaticAudioClipArray[i] = handle;
        if (!game.audioClips[i].scriptName.IsEmpty())
            ccAddExternalScriptObjectHandle(game.audioClips[i].scriptName, &StaticAudioClipArray[i]);
    }
}

// Initializes characters and registers them in the script system
void InitAndRegisterCharacters(GameSetupStruct &game, const LoadedGameEntities &ents)
{
    // ensure at least 1 element, we must register buffer
    StaticCharacterArray.resize(std::max(1, game.numcharacters));

    for (int i = 0; i < game.numcharacters; ++i)
    {
        // TODO: move this to Character's "init" method
        game.chars[i].walking = 0;
        game.chars[i].blinkinterval = 140;
        game.chars[i].blinktimer = game.chars[i].blinkinterval;
        game.chars[i].index_id = i;
        game.chars[i].prevroom = -1;
        game.chars[i].loop = 0;
        game.chars[i].frame = 0;
        game.chars[i].walkwait = -1;
        // register and save handle
        StaticCharacterArray[i] = ccRegisterPersistentObject(&game.chars[i], &ccDynamicCharacter);

        // export the character's script object
        if (!game.chars[i].scrname.IsEmpty())
            ccAddExternalScriptObjectHandle(game.chars[i].scrname, &StaticCharacterArray[i]);
    }

    // extra character properties (because the characters are split into 2 structs now)
    if (ents.CharEx.size() > 0)
    {
        for (int i = 0; i < game.numcharacters; ++i)
        {
            // TODO: move this to Character's "init" method
            charextra[i].blend_mode = ents.CharEx[i].BlendMode;
            charextra[i].spr_anchor = ents.CharEx[i].GraphicAnchor;
            charextra[i].spr_offset = ents.CharEx[i].GraphicOffset;
            charextra[i].UpdateEffectiveValues(&game.chars[i]);
        }
    }
}

// Initializes dialog and registers them in the script system
void InitAndRegisterDialogs(const GameSetupStruct &game)
{
    scrDialog.resize(game.numdialog);
    // ensure at least 1 element, we must register buffer
    StaticDialogArray.resize(std::max(1, game.numdialog));

    for (int i = 0; i < game.numdialog; ++i)
    {
        scrDialog[i].id = i;
        // register and save handle
        StaticDialogArray[i] = ccRegisterPersistentObject(&scrDialog[i], &ccDynamicDialog);

        if (!dialog[i].ScriptName.IsEmpty())
            ccAddExternalScriptObjectHandle(dialog[i].ScriptName, &StaticDialogArray[i]);
    }
}

void RegisterAllGUIControls(const GameSetupStruct &game)
{
    StaticGUIControlsHandles.resize(game.numgui);
    for (int i = 0; i < game.numgui; ++i)
    {
        auto const &gui = guis[i];
        StaticGUIControlsHandles[i] = std::vector<int>();
        StaticGUIControlsHandles[i].resize(gui.GetControlCount());
    }

    for (int i = 0; i < game.numgui; ++i)
    {
        auto const &gui = guis[i];
        for (int j = 0; j < gui.GetControlCount(); j++)
        {
            GUIControl *guio = gui.GetControl(j);
            IScriptObject *mgr;
            switch (gui.GetControlType(j))
            {
            case kGUIButton:
                mgr = &ccDynamicGUIButton;
                break;
            case kGUILabel:
                mgr = &ccDynamicGUILabel;
                break;
            case kGUIInvWindow:
                mgr = &ccDynamicGUIInvWindow;
                break;
            case kGUISlider:
                mgr = &ccDynamicGUISlider;
                break;
            case kGUITextBox:
                mgr = &ccDynamicGUITextBox;
                break;
            case kGUIListBox:
                mgr = &ccDynamicGUIListBox;
                break;
            default:
                mgr = nullptr;
                break;
            }

            if (!mgr)
                continue;
            StaticGUIControlsHandles[i][j] = ccRegisterPersistentObject(guio, mgr); // add ref for engine
            if (!guio->GetName().IsEmpty())
            {
                ccAddExternalScriptObjectHandle(guio->GetName(), &StaticGUIControlsHandles[i][j]);
            }
        }
    }
}

// Initializes gui and registers them in the script system
HError InitAndRegisterGUI(const GameSetupStruct &game)
{
    scrGui.resize(game.numgui);
    // ensure at least 1 element, we must register buffer
    StaticGUIArray.resize(std::max(1, game.numgui));

    for (int i = 0; i < game.numgui; ++i)
    {
        scrGui[i].id = -1;
    }

    GUIRefCollection guictrl_refs(guibuts, guiinv, guilabels, guilist, guislider, guitext);
    for (int i = 0; i < game.numgui; ++i)
    {
        // link controls to their parent guis
        HError err = guis[i].RebuildArray(guictrl_refs);
        if (!err)
            return err;
        scrGui[i].id = i;
        // register and save handle
        IScriptObject *mgr = guis[i].IsTextWindow() ? &ccDynamicTextWindowGUI : &ccDynamicGUI;
        StaticGUIArray[i] = ccRegisterPersistentObject(&scrGui[i], mgr);

        // export the gui script object
        if (!guis[i].GetName().IsEmpty())
            ccAddExternalScriptObjectHandle(guis[i].GetName(), &StaticGUIArray[i]);
    }
    // register and export all the GUI's controls at once
    RegisterAllGUIControls(game);

    return HError::None();
}

// Initializes inventory items and registers them in the script system
void InitAndRegisterInvItems(const GameSetupStruct &game)
{
    scrInv.resize(game.numinvitems);
    // ensure at least 1 element, we must register buffer
    StaticInventoryArray.resize(std::max<uint16_t>(1, game.numinvitems));

    for (int i = 0; i < game.numinvitems; ++i)
    {
        scrInv[i].id = i;
        // register and save handle
        StaticInventoryArray[i] = ccRegisterPersistentObject(&scrInv[i], &ccDynamicInv);

        if (!game.invScriptNames[i].IsEmpty())
            ccAddExternalScriptObjectHandle(game.invScriptNames[i], &StaticInventoryArray[i]);
    }
}

// Register any gui controls that are not present in the managed pool.
// We assume that handle arrays are already created of proper size when the game was loaded,
// so we only need to fill missing elements.
static void RegisterMissingGUIControls(GameSetupStruct &game)
{
    for (int i = 0; i < game.numgui; ++i)
    {
        auto const &gui = guis[i];
        for (int j = 0; j < gui.GetControlCount(); j++)
        {
            GUIControl *guio = gui.GetControl(j);
            IScriptObject *mgr;
            switch (gui.GetControlType(j))
            {
            case kGUIButton:
                mgr = &ccDynamicGUIButton;
                break;
            case kGUILabel:
                mgr = &ccDynamicGUILabel;
                break;
            case kGUIInvWindow:
                mgr = &ccDynamicGUIInvWindow;
                break;
            case kGUISlider:
                mgr = &ccDynamicGUISlider;
                break;
            case kGUITextBox:
                mgr = &ccDynamicGUITextBox;
                break;
            case kGUIListBox:
                mgr = &ccDynamicGUIListBox;
                break;
            default:
                mgr = nullptr;
                break;
            }

            if (mgr)
                StaticGUIControlsHandles[i][j] = ccRegisterPersistentObjectIfMissing(guio, mgr); // add ref for engine
        }
    }
}

// Registers any persistent script objects that are missing from the managed pool,
// e.g. if restoring a save made before they were added to the game.
// We assume that handle arrays are already created of proper size when the game was loaded,
// so we only need to fill missing elements.
void RegisterMissingManagedObjects(GameSetupStruct &game)
{
    for (int i = 0; i < game.numCompatGameChannels; ++i)
        ccRegisterPersistentObjectIfMissing(&scrAudioChannel[i], &ccDynamicAudio);
    for (size_t i = 0; i < game.audioClips.size(); ++i)
        StaticAudioClipArray[i] = ccRegisterPersistentObjectIfMissing(&game.audioClips[i], &ccDynamicAudioClip);
    for (int i = 0; i < game.numcharacters; ++i)
        StaticCharacterArray[i] = ccRegisterPersistentObjectIfMissing(&game.chars[i], &ccDynamicCharacter);
    for (int i = 0; i < game.numdialog; ++i)
        StaticDialogArray[i] = ccRegisterPersistentObjectIfMissing(&scrDialog[i], &ccDynamicDialog);
    for (int i = 0; i < game.numinvitems; ++i)
        StaticInventoryArray[i] = ccRegisterPersistentObjectIfMissing(&scrInv[i], &ccDynamicInv);
    for (int i = 0; i < game.numgui; ++i)
        StaticGUIArray[i] = ccRegisterPersistentObjectIfMissing(&scrGui[i], &ccDynamicGUI);
    RegisterMissingGUIControls(game);
}

// Register room script entity of a given type
template<typename TScriptType>
void RegisterRoomEntities(std::vector<int> &static_arr, TScriptType scr_objs[], size_t count, AGSCCDynamicObject &mgr)
{
    static_arr.resize(count);
    for (size_t i = 0; i < count; ++i)
    {
        scr_objs[i].id = i;
        // register and save handle
        static_arr[i] = ccRegisterPersistentObject(&scr_objs[i], &mgr);
    }
}

// Initializes room entities and registers them in the script system
void InitAndRegisterRoomEntities()
{
    RegisterRoomEntities(StaticHotspotArray, scrHotspot, MAX_ROOM_HOTSPOTS, ccDynamicHotspot);
    RegisterRoomEntities(StaticObjectArray, scrObj, MAX_ROOM_OBJECTS, ccDynamicObject);
    RegisterRoomEntities(StaticRegionArray, scrRegion, MAX_ROOM_REGIONS, ccDynamicRegion);
    RegisterRoomEntities(StaticWalkareaArray, scrWalkarea, MAX_WALK_AREAS, ccDynamicWalkarea);
    RegisterRoomEntities(StaticWalkbehindArray, scrWalkbehind, MAX_WALK_BEHINDS, ccDynamicWalkbehind);
}

// Registers static entity arrays in the script system
void RegisterStaticArrays(GameSetupStruct &game)
{
    StaticHandlesArray.Create(sizeof(int32_t));

    // Game element arrays
    ccAddExternalScriptObject("character", StaticCharacterArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("dialog", StaticDialogArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("gui", StaticGUIArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("inventory", StaticInventoryArray.data(), &StaticHandlesArray);
    // Room element arrays
    ccAddExternalScriptObject("hotspot", StaticHotspotArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("object", StaticObjectArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("region", StaticRegionArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("walkarea", StaticWalkareaArray.data(), &StaticHandlesArray);
    ccAddExternalScriptObject("walkbehind", StaticWalkbehindArray.data(), &StaticHandlesArray);
}

// Initializes various game entities and registers them in the script system
HError InitAndRegisterGameEntities(const LoadedGameEntities &ents)
{
    GameSetupStruct &game = ents.Game;
    InitAndRegisterAudioObjects(game);
    InitAndRegisterCharacters(game, ents);
    InitAndRegisterDialogs(game);
    HError err = InitAndRegisterGUI(game);
    if (!err)
        return err;
    InitAndRegisterInvItems(game);

    InitAndRegisterRoomEntities();

    RegisterStaticArrays(game);

    setup_player_character(game.playercharacter);
    ccAddExternalScriptObjectHandle("player", &_sc_PlayerCharPtr);
    return HError::None();
}

void LoadFonts(GameSetupStruct &game, GameDataVersion data_ver)
{
    set_gamedata_version(data_ver);

    // Supply eligible palette entries for 8-bit WFN grayscale rendering.
    std::array<bool, 256> wfn_palette_eligible = {};

    for (int i = 0; i < 256; ++i)
        wfn_palette_eligible[i] = (game.paluses[i] == PAL_GAMEWIDE);

    set_wfn_palette_eligibility(wfn_palette_eligible);

    for (int i = 0; i < game.numfonts; ++i)
    {
        load_game_font(i, game.fonts[i], data_ver);
    }

    // Additional fixups - after all the fonts are registered
    fixup_game_fonts();
}

// TODO: move lipsync dat reading (and writing?) out to a dedicated module.
enum LipsyncDatVersion
{
    // Version 4 had filename as a fixed-size 14-char array (including terminator)
    kLipSyncVersion_321 = 4, // TODO: find out exact version when this format was introduced
    // Version 3060200 has filename as a unlimited null-terminated string
    kLipSyncVersion_362 = 3060200
};

void LoadLipsyncData()
{
    splipsync.clear();
    numLipLines = 0;
    curLipLine = -1;

    // The sync data lies in the voice pack's own folder, like the voice clips
    auto speechsync = AssetMgr->OpenAsset(Path::ConcatPaths(get_voice_assetpath(), "syncdata.dat"), "voice");
    if (!speechsync)
        return;
    // this game has voice lip sync
    int lipsync_fmt = speechsync->ReadInt32();
    if (lipsync_fmt < kLipSyncVersion_321 || lipsync_fmt > kLipSyncVersion_362)
    {
        Debug::Printf(kDbgMsg_Warn, "Unknown speech lip sync format (%d).\nLip sync disabled.", lipsync_fmt);
        return;
    }

    numLipLines = speechsync->ReadInt32();
    splipsync.resize(numLipLines);
    for (int ee = 0; ee < numLipLines; ee++)
    {
        splipsync[ee].numPhonemes = speechsync->ReadInt16();
        if (lipsync_fmt < kLipSyncVersion_362)
            splipsync[ee].filename.ReadCount(speechsync.get(), 14);
        else
            splipsync[ee].filename.Read(speechsync.get());
        splipsync[ee].endtimeoffs.resize(splipsync[ee].numPhonemes);
        speechsync->ReadArrayOfInt32(splipsync[ee].endtimeoffs.data(), splipsync[ee].numPhonemes);
        splipsync[ee].frame.resize(splipsync[ee].numPhonemes);
        speechsync->ReadArrayOfInt16(splipsync[ee].frame.data(), splipsync[ee].numPhonemes);
    }
    Debug::Printf(kDbgMsg_Info, "Lipsync data found and loaded");
}

void InitGameResolution(GameSetupStruct &game, GameDataVersion data_ver)
{
    const Size game_size = game.GetGameRes();
    Debug::Printf(kDbgMsg_Info, "Game native resolution: %d x %d (%d bit)", game_size.Width, game_size.Height,
        game.color_depth * 8);

    // Assign general game viewports
    Rect viewport = RectWH(game_size);
    play.SetMainViewport(viewport);
    play.SetUIViewport(viewport);

    // Assign ScriptSystem's resolution variables
    scsystem.width = game.GetGameRes().Width;
    scsystem.height = game.GetGameRes().Height;
    scsystem.coldepth = game.GetColorDepth();
    scsystem.viewport_width = play.GetMainViewport().GetWidth();
    scsystem.viewport_height = play.GetMainViewport().GetHeight();
}

HGameInitError InitGameState(const LoadedGameEntities &ents, GameDataVersion data_ver)
{
    GameSetupStruct &game = ents.Game;
    const ScriptAPIVersion base_api = (ScriptAPIVersion)game.options[OPT_BASESCRIPTAPI];
    const ScriptAPIVersion compat_api = (ScriptAPIVersion)game.options[OPT_SCRIPTCOMPATLEV];
    const char *base_api_name = GetScriptAPIName(base_api);
    const char *compat_api_name = GetScriptAPIName(compat_api);
    Debug::Printf(kDbgMsg_Info, "Requested script API: %s (%d), compat level: %s (%d)",
        base_api >= 0 && base_api <= kScriptAPI_Current ? base_api_name : "unknown", base_api,
        compat_api >= 0 && compat_api <= kScriptAPI_Current ? compat_api_name : "unknown", compat_api);
    // If the game was compiled using unsupported version of the script API,
    // we warn about potential incompatibilities but proceed further.
    if (game.options[OPT_BASESCRIPTAPI] > kScriptAPI_Current)
        platform->DisplayAlert(
            "Warning: this game requests a higher version of AGS script API, it may not run correctly or run at all.");

    //
    // 1. Check that the loaded data is valid and compatible with the current
    // engine capabilities.
    //
    if (game.numfonts == 0)
        return new GameInitError(kGameInitErr_NoFonts);

    //
    // 3. Allocate and init game objects
    //
    spriteset.EnlargeTo(ents.SpriteCount - 1);
    charextra.resize(game.numcharacters);
    guis = std::move(ents.Guis);
    guibuts = std::move(ents.GuiControls.Buttons);
    guiinv = std::move(ents.GuiControls.InvWindows);
    guilabels = std::move(ents.GuiControls.Labels);
    guilist = std::move(ents.GuiControls.ListBoxes);
    guislider = std::move(ents.GuiControls.Sliders);
    guitext = std::move(ents.GuiControls.TextBoxes);
    GUI::Context.GameColorDepth = game.GetColorDepth();
    GUI::Context.Spriteset = &spriteset;
    GUIRefCollection guictrl_refs(guibuts, guiinv, guilabels, guilist, guislider, guitext);
    GUI::RebuildGUI(guis, guictrl_refs);
    views = std::move(ents.Views);
    play.audioclipProps.resize(game.audioClips.size());
    play.charProps.resize(game.numcharacters);
    play.dialogProps.resize(game.numdialog);
    play.guiProps.resize(game.numgui);
    play.guicontrolProps[kGUIButton].resize(guibuts.size());
    play.guicontrolProps[kGUILabel].resize(guilabels.size());
    play.guicontrolProps[kGUIInvWindow].resize(guiinv.size());
    play.guicontrolProps[kGUISlider].resize(guislider.size());
    play.guicontrolProps[kGUITextBox].resize(guitext.size());
    play.guicontrolProps[kGUIListBox].resize(guilist.size());
    play.invProps.resize(game.numinvitems);
    dialog = std::move(ents.Dialogs);
    // Set number of game channels corresponding to the loaded game version
    game.numGameChannels = MAX_GAME_CHANNELS;
    game.numCompatGameChannels = MAX_GAME_CHANNELS;
    HError err = InitAndRegisterGameEntities(ents);
    if (!err)
        return new GameInitError(err, kGameInitErr_EntityInitFail);
    LoadFonts(game, data_ver);
    LoadLipsyncData();

    //
    // 4. Initialize certain runtime variables
    //
    // TODO: merge this with engine_init_game_settings()
    game_paused = 0; // reset the game paused flag
    ifacepopped = -1;

    String svg_suffix;
    if (game.saveGameFileExtension[0] != 0)
        svg_suffix.Format(".%s", game.saveGameFileExtension);
    set_save_game_suffix(svg_suffix);

    play.fade_effect = game.options[OPT_FADETYPE];
    play.std_gui_textheight = get_font_height_outlined(FONT_NORMAL) + 1;
    play.enable_antialiasing = usetup.AntialiasSprites;
    play.SetGameTextLanguage(game.GameTextLanguage);
    if (game.GameInfo.count("dev_error_text") > 0)
        play.SetGameErrorText(game.GameInfo["dev_error_text"]);
    SetBaseTextParser(CreateTextParser(game.dict.get(), true, play.GetTextLocaleName()));
    SetTranslationTextParser(CreateTextParser(game.dict.get(), true, play.GetTextLocaleName()));

    //
    // 5. Initialize runtime state of certain game objects
    //
    InitGameResolution(game, data_ver);
    prepare_gui_runtime(true /* startup */);
    calculate_reserved_channel_count();
    // Default viewport and camera, draw data, etc, should be created when resolution is set
    play.CreatePrimaryViewportAndCamera();
    init_game_drawdata();

    //
    // 6. Register engine API exports
    // NOTE: we must do this before plugin start, because some plugins may
    // require access to script API at initialization time.
    //
    InitScriptExec();
    setup_script_exports(base_api, compat_api);

    //
    // 7. Start up plugins
    //
    pl_register_plugins(ents.PluginInfos, !usetup.Override.NoPlugins);
    pl_startup_plugins();

    //
    // 8. Create script modules
    // NOTE: we must do this after plugins, because some plugins may export
    // script symbols too.
    //

    std::vector<ccScript *> sc_modules;
    for (const auto &us : ents.ScriptModules)
        sc_modules.push_back(us.get());
    err = CreateRuntimeScripts(ents.GlobalScript.get(), sc_modules, ents.ScriptModuleNames, ents.DialogScript.get());
    if (!err)
        return new GameInitError(err, kGameInitErr_ScriptInitFailed);
    err = LinkGlobalScripts();
    if (!err)
        return new GameInitError(err, kGameInitErr_ScriptInitFailed);

    // Apply accessibility options, must be done last, because some
    // may override startup game settings.
    ApplyAccessibilityOptions(play, usetup);
    // Applies behavior options, also hacks and backwards compatibility fixes
    ApplyBehaviorOptions(game, play, usetup);

    // Optionally dump joint RTTI into the log
    if (logScriptRTTI && RuntimeScript::GetJointRTTI())
    {
        Debug::Printf(PrintRTTI(RuntimeScript::GetJointRTTI()->AsConstRTTI()));
    }

    return HGameInitError::None();
}

void ApplyAccessibilityOptions(GamePlayState &play, const GameSetup &setup)
{
    if (setup.Access.SpeechSkipStyle != kSkipSpeechNone)
    {
        play.speech_skip_style = user_to_internal_skip_speech(setup.Access.SpeechSkipStyle);
    }
    if (setup.Access.TextSkipStyle != kSkipSpeechNone)
    {
        play.skip_display = setup.Access.TextSkipStyle;
    }
    if (setup.Access.TextReadSpeed > 0)
    {
        play.text_speed = setup.Access.TextReadSpeed;
        play.text_min_display_time_ms = Math::Clamp((int)(1000 * (15.f / setup.Access.TextReadSpeed)), 1000, 3000);
    }
    if (setup.Access.SpeechMode != kSpeech_None)
    {
        play.speech_mode = setup.Access.SpeechMode;
    }
    if (setup.Access.AlwaysWaitForText)
    {
        play.speech_always_wait_for_text = true;
    }
}

void ApplyBehaviorOptions(GameSetupStruct &game, GamePlayState &play, const GameSetup &setup)
{
    // CLNUP: remove in AGS 4 (all of the below relate to running pre-3.6.3 versions)

    // First designate the default behavior settings, depending on game data version
    std::array<bool, kNum_RBS> rbo = { 0 };
    rbo[kRBO_SmoothWalkTransition] = (loaded_game_file_version >= kGameVersion_361);
    rbo[kRBO_ApplyGUITextDirection] = (loaded_game_file_version >= kGameVersion_361);
    rbo[kRBO_ApplyDialogOptionTextAlignment] = (loaded_game_file_version >= kGameVersion_363);
    rbo[kRBO_NoTextPropertyAutoTranslate] = (loaded_game_file_version >= kGameVersion_363_14);

    // Now apply overrides from config, *BUT* these only enable disabled options,
    // and never disable enabled ones (because that might break or "downgrade" modern games).
    for (size_t i = 0; i < kNum_RBS; ++i)
    {
        rbo[i] |= setup.BehaviorOverrides[i];
    }
    play.SetRBSwitches(rbo);

    GUI::Options.ApplyTextDirection = play.GetRBSwitches()[kRBO_ApplyGUITextDirection];
}

void PrintBehaviorOptions(const GameSetupStruct &game, const GamePlayState &play)
{
    // Runtime Behavior Switches
    {
        Debug::Printf("Runtime behavior switches:");
        const auto &rbs_values = play.GetRBSwitches();
        for (size_t i = kRBS_Dummy + 1; i < kNum_RBS; ++i)
        {
            assert(RBSwitchNames[i] != nullptr);
            Debug::Printf("\t%s = %d", RBSwitchNames[i], static_cast<int>(rbs_values[i]));
        }
    }
}

} // namespace Engine
} // namespace AGS
