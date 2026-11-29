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
#include "util/path.h"
#include "util/string_compat.h"
#include "util/string_utils.h"

using namespace Common;
using namespace Engine;

extern ScriptSystem scsystem;
extern std::vector<ViewStruct> views;
extern SpriteCache spriteset;

extern CCGUIObject ccDynamicGUIObject;
extern CCCharacter ccDynamicCharacter;
extern CCHotspot   ccDynamicHotspot;
extern CCRegion    ccDynamicRegion;
extern CCInventory ccDynamicInv;
extern CCGUI       ccDynamicGUI;
extern CCObject    ccDynamicObject;
extern CCDialog    ccDynamicDialog;
extern CCAudioChannel ccDynamicAudio;
extern CCAudioClip ccDynamicAudioClip;
extern ScriptObject scrObj[MAX_ROOM_OBJECTS];
extern std::vector<ScriptGUI> scrGui;
extern ScriptHotspot scrHotspot[MAX_ROOM_HOTSPOTS];
extern ScriptRegion scrRegion[MAX_ROOM_REGIONS];
extern ScriptInvItem scrInv[MAX_INV];
extern ScriptAudioChannel scrAudioChannel[MAX_GAME_CHANNELS];

// Old dialog support (defined in ac/dialog)
extern std::vector<std::vector<uint8_t>> old_dialog_scripts;
extern std::vector<String> old_speech_lines;

// Lipsync
extern std::vector<SpeechLipSyncLine> splipsync;
extern int numLipLines, curLipLine, curLipLinePhoneme;

extern AGSCCStaticObject GlobalStaticManager;
CCStaticArray StaticCharacterArray;
CCStaticArray StaticObjectArray;
CCStaticArray StaticGUIArray;
CCStaticArray StaticHotspotArray;
CCStaticArray StaticRegionArray;
CCStaticArray StaticInventoryArray;
CCStaticArray StaticDialogArray;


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
    case kGameInitErr_NoGlobalScript:
        return "No global script in game.";
    case kGameInitErr_ScriptLinkFailed:
        return "Script link failed.";
    }
    return "Unknown error.";
}

// Initializes audio channels and clips and registers them in the script system
void InitAndRegisterAudioObjects(GameSetupStruct &game)
{
    for (int i = 0; i < game.numCompatGameChannels; ++i)
    {
        scrAudioChannel[i].id = i;
        ccRegisterManagedObject(&scrAudioChannel[i], &ccDynamicAudio);
    }

    for (size_t i = 0; i < game.audioClips.size(); ++i)
    {
        // Note that as of 3.5.0 data format the clip IDs are still restricted
        // to actual item index in array, so we don't make any difference
        // between game versions, for now.
        game.audioClips[i].id = i;
        ccRegisterManagedObject(&game.audioClips[i], &ccDynamicAudioClip);
        if (!game.audioClips[i].scriptName.IsEmpty())
            ccAddExternalScriptObject(game.audioClips[i].scriptName, &game.audioClips[i], &ccDynamicAudioClip);
    }
}

// Initializes characters and registers them in the script system
void InitAndRegisterCharacters(GameSetupStruct &game)
{
    for (int i = 0; i < game.numcharacters; ++i)
    {
        game.chars[i].walking = 0;
        game.chars[i].animating = 0;
        game.chars[i].pic_xoffs = 0;
        game.chars[i].pic_yoffs = 0;
        game.chars[i].blinkinterval = 140;
        game.chars[i].blinktimer = game.chars[i].blinkinterval;
        game.chars[i].index_id = i;
        game.chars[i].prevroom = -1;
        game.chars[i].loop = 0;
        game.chars[i].frame = 0;
        game.chars[i].walkwait = -1;
        ccRegisterManagedObject(&game.chars[i], &ccDynamicCharacter);

        // export the character's script object
        if (!game.chars2[i].scrname_new.IsEmpty())
            ccAddExternalScriptObject(game.chars2[i].scrname_new, &game.chars[i], &ccDynamicCharacter);
    }
}

// Initializes dialog and registers them in the script system
void InitAndRegisterDialogs(GameSetupStruct &game)
{
    scrDialog.resize(std::max(1, game.numdialog)); // ensure at least 1 element, we must register buffer
    for (int i = 0; i < game.numdialog; ++i)
    {
        scrDialog[i].id = i;
        scrDialog[i].reserved = 0;
        ccRegisterManagedObject(&scrDialog[i], &ccDynamicDialog);

        if (!dialog[i].ScriptName.IsEmpty())
            ccAddExternalScriptObject(dialog[i].ScriptName, &scrDialog[i], &ccDynamicDialog);
    }
}

// Initializes gui and registers them in the script system
HError InitAndRegisterGUI(GameSetupStruct &game)
{
    scrGui.resize(std::max(1, game.numgui)); // ensure at least 1 element, we must register buffer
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
        // register and export all the GUI's controls
        for (int c = 0; c < guis[i].GetControlCount(); ++c)
            ccRegisterManagedObject(guis[i].GetControl(c), &ccDynamicGUIObject);
        export_gui_controls(i);
        scrGui[i].id = i;
        ccRegisterManagedObject(&scrGui[i], &ccDynamicGUI);
        if (!guis[i].GetName().IsEmpty())
            ccAddExternalScriptObject(guis[i].GetName(), &scrGui[i], &ccDynamicGUI);
    }
    return HError::None();
}

// Initializes inventory items and registers them in the script system
void InitAndRegisterInvItems(GameSetupStruct &game)
{
    for (int i = 0; i < MAX_INV; ++i)
    {
        scrInv[i].id = i;
        scrInv[i].reserved = 0;
        ccRegisterManagedObject(&scrInv[i], &ccDynamicInv);

        if (!game.invScriptNames[i].IsEmpty())
            ccAddExternalScriptObject(game.invScriptNames[i], &scrInv[i], &ccDynamicInv);
    }
}

// Initializes room hotspots and registers them in the script system
void InitAndRegisterHotspots()
{
    for (int i = 0; i < MAX_ROOM_HOTSPOTS; ++i)
    {
        scrHotspot[i].id = i;
        scrHotspot[i].reserved = 0;
        ccRegisterManagedObject(&scrHotspot[i], &ccDynamicHotspot);
    }
}

// Initializes room objects and registers them in the script system
void InitAndRegisterRoomObjects()
{
    for (int i = 0; i < MAX_ROOM_OBJECTS; ++i)
    {
        ccRegisterManagedObject(&scrObj[i], &ccDynamicObject);
    }
}

// Initializes room regions and registers them in the script system
void InitAndRegisterRegions()
{
    for (int i = 0; i < MAX_ROOM_REGIONS; ++i)
    {
        scrRegion[i].id = i;
        scrRegion[i].reserved = 0;
        ccRegisterManagedObject(&scrRegion[i], &ccDynamicRegion);
    }
}

// Registers static entity arrays in the script system
void RegisterStaticArrays(GameSetupStruct &game)
{
    StaticCharacterArray.Create(&ccDynamicCharacter, sizeof(CharacterInfo), sizeof(CharacterInfo));
    StaticObjectArray.Create(&ccDynamicObject, sizeof(ScriptObject), sizeof(ScriptObject));
    StaticGUIArray.Create(&ccDynamicGUI, sizeof(ScriptGUI), sizeof(ScriptGUI));
    StaticHotspotArray.Create(&ccDynamicHotspot, sizeof(ScriptHotspot), sizeof(ScriptHotspot));
    StaticRegionArray.Create(&ccDynamicRegion, sizeof(ScriptRegion), sizeof(ScriptRegion));
    StaticInventoryArray.Create(&ccDynamicInv, sizeof(ScriptInvItem), sizeof(ScriptInvItem));
    StaticDialogArray.Create(&ccDynamicDialog, sizeof(ScriptDialog), sizeof(ScriptDialog));

    ccAddExternalStaticArray("character", game.chars.data(), &StaticCharacterArray);
    ccAddExternalStaticArray("object", &scrObj[0], &StaticObjectArray);
    ccAddExternalStaticArray("gui", scrGui.data(), &StaticGUIArray);
    ccAddExternalStaticArray("hotspot", &scrHotspot[0], &StaticHotspotArray);
    ccAddExternalStaticArray("region", &scrRegion[0], &StaticRegionArray);
    ccAddExternalStaticArray("inventory", &scrInv[0], &StaticInventoryArray);
    ccAddExternalStaticArray("dialog", scrDialog.data(), &StaticDialogArray);
}

// Initializes various game entities and registers them in the script system
HError InitAndRegisterGameEntities(GameSetupStruct &game)
{
    InitAndRegisterAudioObjects(game);
    InitAndRegisterCharacters(game);
    InitAndRegisterDialogs(game);
    HError err = InitAndRegisterGUI(game);
    if (!err)
        return err;
    InitAndRegisterInvItems(game);

    InitAndRegisterHotspots();
    InitAndRegisterRegions();
    InitAndRegisterRoomObjects();

    RegisterStaticArrays(game);

    setup_player_character(game.playercharacter);
    if (loaded_game_file_version >= kGameVersion_270)
        ccAddExternalScriptObject("player", &_sc_PlayerCharPtr, &GlobalStaticManager);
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
        if (load_game_font(i, game.fonts[i], data_ver))
        {
            // Save resulting font's filename
            if (game.fonts[i].FileName.IsEmpty())
                game.fonts[i].FileName = get_font_file(i);
        }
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
    auto speechsync = AssetMgr->OpenAsset(
        Path::ConcatPaths(get_voice_assetpath(), "syncdata.dat"), "voice");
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

// Convert guis position and size to proper game resolution.
// Necessary for pre 3.1.0 games only to sync with modern engine.
static void ConvertGuiToGameRes(GameSetupStruct &game, GameDataVersion data_ver)
{
    if (data_ver >= kGameVersion_310)
        return;

    const int mul = game.GetDataUpscaleMult();
    for (int i = 0; i < game.numcursors; ++i)
    {
        game.mcurs[i].hotx *= mul;
        game.mcurs[i].hoty *= mul;
    }

    for (int i = 0; i < game.numinvitems; ++i)
    {
        game.invinfo[i].hotx *= mul;
        game.invinfo[i].hoty *= mul;
    }

    for (int i = 0; i < game.numgui; ++i)
    {
        GUIMain *gui = &guis[i];
        gui->SetPosition(gui->GetPosition() * mul);
        if (gui->GetWidth() < 1)
            gui->SetWidth(1);
        if (gui->GetHeight() < 1)
            gui->SetHeight(1);
        // This is probably a way to fix GUIs meant to be covering whole screen
        if (gui->GetWidth() == game.GetDataRes().Width - 1)
            gui->SetWidth(game.GetDataRes().Width);

        gui->SetSize(gui->GetSize() * mul);

        gui->SetPopupAtY(gui->GetPopupAtY() * mul);

        for (int j = 0; j < gui->GetControlCount(); ++j)
        {
            GUIObject *guio = gui->GetControl(j);
            guio->SetPosition(guio->GetPosition() * mul);
            guio->SetSize(guio->GetSize() * mul);
        }
    }
}

// Convert certain coordinates to data resolution (only if it's different from game resolution).
// Necessary for 3.1.0 and above games with legacy "low-res coordinates" setting.
static void ConvertObjectsToDataRes(GameSetupStruct &game, GameDataVersion data_ver)
{
    if (data_ver < kGameVersion_310 || game.GetDataUpscaleMult() == 1)
        return;

    const int mul = game.GetDataUpscaleMult();
    for (int i = 0; i < game.numcharacters; ++i) 
    {
        game.chars[i].x /= mul;
        game.chars[i].y /= mul;
    }

    for (auto &inv : guiinv)
    {
        inv.SetItemDimensions(inv.GetItemWidth() / mul, inv.GetItemHeight() / mul);
    }
}

void InitGameResolution(GameSetupStruct &game, GameDataVersion data_ver)
{
    Debug::Printf("Initializing resolution settings");
    const Size game_size = game.GetGameRes();
    Debug::Printf(kDbgMsg_Info, "Game native resolution: %d x %d (%d bit)%s", game_size.Width, game_size.Height, game.color_depth * 8,
        game.IsLegacyLetterbox() ? " letterbox-by-design" : "");

    // Backwards compatible resolution conversions
    ConvertGuiToGameRes(game, data_ver);
    ConvertObjectsToDataRes(game, data_ver);

    // Assign general game viewports
    Rect viewport = RectWH(game_size);
    play.SetMainViewport(viewport);
    play.SetUIViewport(viewport);
    
    // Assign ScriptSystem's resolution variables
    scsystem.width = game.GetGameRes().Width;
    scsystem.height = game.GetGameRes().Height;
    scsystem.coldepth = game.GetColorDepth();
    scsystem.viewport_width = game_to_data_coord(play.GetMainViewport().GetWidth());
    scsystem.viewport_height = game_to_data_coord(play.GetMainViewport().GetHeight());
}

HGameInitError InitGameState(const LoadedGameEntities &ents, GameDataVersion data_ver)
{
    GameSetupStruct &game = ents.Game;
    const ScriptAPIVersion base_api = (ScriptAPIVersion)game.options[OPT_BASESCRIPTAPI];
    const ScriptAPIVersion compat_api = (ScriptAPIVersion)game.options[OPT_SCRIPTCOMPATLEV];
    if (data_ver >= kGameVersion_341)
    {
        const char *base_api_name = GetScriptAPIName(base_api);
        const char *compat_api_name = GetScriptAPIName(compat_api);
        Debug::Printf(kDbgMsg_Info, "Requested script API: %s (%d), compat level: %s (%d)",
                    base_api >= 0 && base_api <= kScriptAPI_Current ? base_api_name : "unknown", base_api,
                    compat_api >= 0 && compat_api <= kScriptAPI_Current ? compat_api_name : "unknown", compat_api);
    }
    // If the game was compiled using unsupported version of the script API,
    // we warn about potential incompatibilities but proceed further.
    if (game.options[OPT_BASESCRIPTAPI] > kScriptAPI_Current)
        platform->DisplayAlert("Warning: this game requests a higher version of AGS script API, it may not run correctly or run at all.");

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
    mls.resize(game.numcharacters + MAX_ROOM_OBJECTS + 1);
    guis = std::move(ents.Guis);
    guibuts = std::move(ents.GuiControls.Buttons);
    guiinv = std::move(ents.GuiControls.InvWindows);
    guilabels = std::move(ents.GuiControls.Labels);
    guilist = std::move(ents.GuiControls.ListBoxes);
    guislider = std::move(ents.GuiControls.Sliders);
    guitext = std::move(ents.GuiControls.TextBoxes);
    GUI::Context.Spriteset = &spriteset;
    GUIRefCollection guictrl_refs(guibuts, guiinv, guilabels, guilist, guislider, guitext);
    GUI::RebuildGUI(guis, guictrl_refs);
    views = std::move(ents.Views);
    play.charProps.resize(game.numcharacters);
    dialog = std::move(ents.Dialogs);
    old_dialog_scripts = std::move(ents.OldDialogScripts);
    old_speech_lines = std::move(ents.OldSpeechLines);
    // Set number of game channels corresponding to the loaded game version
    if (loaded_game_file_version < kGameVersion_360)
    {
        game.numGameChannels = MAX_GAME_CHANNELS_v320;
        game.numCompatGameChannels = TOTAL_AUDIO_CHANNELS_v320;
    }
    else
    {
        game.numGameChannels = MAX_GAME_CHANNELS;
        game.numCompatGameChannels = MAX_GAME_CHANNELS;
    }
    HError err = InitAndRegisterGameEntities(game);
    if (!err)
        return new GameInitError(err, kGameInitErr_EntityInitFail);
    LoadFonts(game, data_ver);
    LoadLipsyncData();

    //
    // 4. Initialize certain runtime variables
    //
    // TODO: merge this with engine_init_game_settings()
    game_paused = 0;  // reset the game paused flag
    ifacepopped = -1;

    String svg_suffix;
    if (game.saveGameFileExtension[0] != 0)
        svg_suffix.Format(".%s", game.saveGameFileExtension);
    set_save_game_suffix(svg_suffix);

    play.score_sound = game.scoreClipID;
    play.fade_effect = game.options[OPT_FADETYPE];
    play.std_gui_textheight = get_font_height_outlined(FONT_NORMAL) + 1;
    play.enable_antialiasing = usetup.AntialiasSprites;
    play.SetGameTextLanguage(game.GameTextLanguage);
    if (game.GameInfo.count("dev_error_text") > 0)
        play.SetGameErrorText(game.GameInfo["dev_error_text"]);
    SetBaseTextParser(CreateTextParser(game.dict.get(), get_uformat() == U_UTF8, play.GetTextLocaleName()));
    SetTranslationTextParser(CreateTextParser(game.dict.get(), get_uformat() == U_UTF8, play.GetTextLocaleName()));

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
    // NOTE: games prior to 2.56 did not do infinite loop checks, and some games depend on that
    ccSetScriptAliveTimer(1000 / 60u, 1000u, loaded_game_file_version >= kGameVersion_256 ? 150000u : 0u);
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
    if (!ents.GlobalScript)
        return new GameInitError(kGameInitErr_NoGlobalScript);
    gamescript = ents.GlobalScript;
    dialogScriptsScript = ents.DialogScript;
    numScriptModules = ents.ScriptModules.size();
    scriptModules = ents.ScriptModules;
    scriptModuleNames = ents.ScriptModuleNames;
    AllocScriptModules();
    err = create_game_scripts();
    if (!err)
        return new GameInitError(err, kGameInitErr_ScriptLinkFailed);

    // Apply accessibility options, must be done last, because some
    // may override startup game settings.
    ApplyAccessibilityOptions(play, usetup);
    // Applies behavior options, also hacks and backwards compatibility fixes
    ApplyBehaviorOptions(game, play, usetup);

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
        play.skip_timed_display = setup.Access.TextSkipStyle;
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
    // First designate the default behavior settings, depending on game data version
    std::array<bool, kNum_RBS> rbo = {0};
    rbo[kRBO_SmoothWalkTransition] = (loaded_game_file_version >= kGameVersion_361);
    rbo[kRBO_ApplyGUITextDirection] = (loaded_game_file_version >= kGameVersion_361);
    rbo[kRBO_ApplyDialogOptionTextAlignment]= (loaded_game_file_version >= kGameVersion_363);
    rbo[kRBO_NoTextPropertyAutoTranslate]= (loaded_game_file_version >= kGameVersion_363_14);

    // Now apply overrides from config, *BUT* these only enable disabled options,
    // and never disable enabled ones (because that might break or "downgrade" modern games).
    for (size_t i = 0; i < kNum_RBS; ++i)
    {
        rbo[i] |= setup.BehaviorOverrides[i];
    }
    play.SetRBSwitches(rbo);

    if (setup.Override.NewKeyHandling)
    {
        game.options[OPT_KEYHANDLEAPI] = 1;
    }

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
