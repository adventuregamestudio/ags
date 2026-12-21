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
#ifndef __AC_RUNTIMEDEFINES_H
#define __AC_RUNTIMEDEFINES_H

#include <array>
#include "ac/common_defines.h"
#include "ac/game_version.h"

// Max old-style script string length
#define MAX_MAXSTRLEN 200

#define INVALID_X  30000
#define LEGACY_MAX_CHAR_INVENTORY 500
// Max character inventory capacity is limited by SCR_NO_VALUE,
// because that was AddInventory's index parameter's default value.
// May up to INT32_MAX in AGS 4.x, but keep here for backwards compatibility.
#define MAX_CHAR_INVENTORY 31998
#define LEGACY_MAX_TIMERS 21
#define LEGACY_MAX_QUEUED_MUSIC 10
#define MAX_PARSED_WORDS 15

#define GLED_INTERACTION 1
#define GLED_EFFECTS     2 

// Common command arguments
// HISTORICAL NOTE: These numbers were chosen arbitrarily -- the idea is
// to make sure that the user gets the parameters the right way round
// Walk (pathfinding) modes
#define ANYWHERE       304
#define WALKABLE_AREAS 305
// Blocking / non-blocking action
#define BLOCKING       919
#define IN_BACKGROUND  920
// Direction of animation
#define FORWARDS       1062
#define BACKWARDS      1063
// Stop / don't stop when changing a view
#define STOP_MOVING    1
#define KEEP_MOVING    0

#define SCR_NO_VALUE   31998
#define SCR_COLOR_TRANSPARENT 0

#define FONT_STATUSBAR  0
#define FONT_NORMAL     play.normal_font
#define FONT_SPEECH     play.speech_font

// Fixed Overlay IDs
// Standard message box (see Display command)
#define OVER_TEXTMSG  1
// Complete speech overlay (QFG4 speech style)
#define OVER_COMPLETE 2
// Speech portrait
#define OVER_PICTURE  3
// Speech text (in textwindow or not)
#define OVER_TEXTSPEECH 4
#define OVER_FIRSTFREE 5
#define OVER_CUSTOM   -1
// FIXME: this constant is assigned to the Overlay's x coordinate,
// which is ugly and prone to mistakes, store as Overlay's flag instead

// These are possibly actions scheduled to run after "wait";
// but only FOR_EXITLOOP is used currently;
// other FOR_* types are deprecated since at least v2.5.
// Judging by the old comment in code, FOR_SCRIPT is for v2.1 and earlier.
#define FOR_ANIMATION 1
#define FOR_SCRIPT    2
#define FOR_EXITLOOP  3

// an actsps index offset for characters
#define ACTSP_OBJSOFF (MAX_ROOM_OBJECTS)
// a 1-based movelist index offset for characters
#define CHMLSOFFS (1 + MAX_ROOM_OBJECTS)

#define EVENT_NONE       0
#define EVENT_INPROGRESS 1
#define EVENT_CLAIMED    2

// Values for GameState::stop_dialog_at_end;
// tell what to do with the current Dialog after returning from the option script
#define DIALOG_NONE      0
#define DIALOG_RUNNING   1
#define DIALOG_STOP      2
#define DIALOG_NEWROOM   100
#define DIALOG_NEWTOPIC  12000

// Internal skip style flags, for speech/display, wait;
// theoretically correspond to InputType in script (with a 24-bit shift)
#define SKIP_NONE       0x00
#define SKIP_AUTOTIMER  0x01
#define SKIP_KEYPRESS   0x02
#define SKIP_MOUSECLICK 0x04
#define SKIP_GAMEPAD    0x08
#define SKIP_TOUCH      0x10
// Bit shift for packing skip type into result
#define SKIP_RESULT_TYPE_SHIFT 24
// Bit mask for packing skip key/button data into result
#define SKIP_RESULT_DATA_MASK  0x00FFFFFF

#define LOCTYPE_NOTHING 0
#define LOCTYPE_HOTSPOT 1
#define LOCTYPE_CHAR    2
#define LOCTYPE_OBJ     3
#define LOCTYPE_INVITEM 4

#define MAX_DYNAMIC_SURFACES 20

// topmost save index to be listed with a FillSaveGameList command
#define LEGACY_TOP_LISTEDSAVESLOT 50
// topmost save index to be listed with a Save/RestoreGameDialog command
#define LEGACY_TOP_BUILTINDIALOGSAVESLOT 20
// topmost supported save slot index
#define TOP_SAVESLOT 999
// save slot reserved for the "restart point"
#define TOP_SAVESLOT 999
// save slot reserved for the "restart point"
#define RESTART_POINT_SAVE_GAME_NUMBER 999

// Script API SortStyle
enum ScriptSortStyle
{
    kScNotSorted     = 0,
    kScSorted        = 1,
};

// Script API SortDirection
enum ScriptSortDirection
{
    kScSortNone       = 0,
    kScSortAscending  = 1,
    kScSortDescending = 2,
};

// Script API StringCompareStyle
enum ScriptStringComparison
{
    // NOTE: these constants are made as a combination of flags,
    // for easier comparison mode selection
    kScCaseSensitiveFlag = 0x1,
    kScLocaleAwareFlag   = 0x2,

    kScCaseInsensitive = 0,
    kScCaseSensitive   = 1,
    kScCaseInsensitiveLocaleAware = 2,
    kScCaseSensitiveLocaleAware = 3,
};

// Script API FileSortStyle
enum ScriptFileSortStyle
{
    kScFileSort_None = 0, // undefined order
    kScFileSort_Name = 1, // by file name
    kScFileSort_Time = 2, // by last write time
};

// Animation flow mode
// NOTE: the constant values correspond to the script's RepeatStyle
enum AnimFlowStyle
{
    // For non-initialized animation object
    kAnimFlow_None = -1,
    // Animates once and stops at the *last* frame
    kAnimFlow_Once = 0,
    // Animates infinitely, wrapping from the last frame to the first frame
    kAnimFlow_Repeat = 1,
    // Animates once and stops, resetting to the very first frame
    kAnimFlow_OnceAndReset = 2,
    // Animates once in the starting direction, and another in reverse,
    // stops at the first frame after returning back
    kAnimFlow_OnceAndBack = 3,
    // Animates infinitely, changing direction each time when reaching
    // either last or first frame.
    kAnimFlow_RepeatAlternate = 4,

    kAnimFlow_First = kAnimFlow_Once,
    kAnimFlow_Last = kAnimFlow_RepeatAlternate
};

// Animation direction (current direction)
enum AnimFlowDirection
{
    kAnimDirForward = 0,
    kAnimDirBackward = 1
};

// Defines basic animation parameters; where "animation" may be any continuous action.
struct AnimFlowParams
{
    AnimFlowStyle Flow = kAnimFlow_None;
    AnimFlowDirection InitialDirection = kAnimDirForward;
    AnimFlowDirection Direction = kAnimDirForward;

    AnimFlowParams() = default;
    AnimFlowParams(AnimFlowStyle flow, AnimFlowDirection dir)
        : Flow(flow), InitialDirection(dir), Direction(dir) {}
    AnimFlowParams(AnimFlowStyle flow, AnimFlowDirection init_dir, AnimFlowDirection cur_dir)
        : Flow(flow), InitialDirection(init_dir), Direction(cur_dir) {}

    static AnimFlowParams DefaultOnce() { return AnimFlowParams(kAnimFlow_Once, kAnimDirForward); }

    inline bool IsValid() const { return Flow != kAnimFlow_None; }
    inline bool IsRepeating() const
    {
        switch (Flow)
        {
        case kAnimFlow_Repeat: return true;
        default: return false;
        }
    }
    inline bool IsForward() const { return Direction == kAnimDirForward; }
};

// RunPathParams is an alias used for clarity of purpose
typedef AnimFlowParams RunPathParams;

// View animation parameters;
// define how the individual view-frame animation should be running
//
// TODO: I suggest remaking this into a parent class for objects that
// do view animations, e.g. a ViewBasedObject class, and inherit runtime
// Character, RoomObject and AnimatedButton from this. The only thing
// that prevented from doing this is that CharacterInfo in Common contains
// view/loop/frame fields, and it would require a bigger code adjustment
// in order to move these into a runtime character class (like CharacterExtras at the time).
// When we have a base class, SetFirstAnimFrame() and CycleViewAnim()
// functions naturally become its methods (probably renamed).
struct ViewAnimateParams : public AnimFlowParams
{
    // General frame delay for this animation
    int Delay = 0;
    // Volume of the frame-linked sounds (relative factor)
    int AudioVolume = 100;

    ViewAnimateParams() = default;
    ViewAnimateParams(AnimFlowStyle flow, AnimFlowDirection dir, int delay, int avolume)
        : AnimFlowParams(flow, dir)
        , Delay(delay)
        , AudioVolume(avolume)
    {
    }
    ViewAnimateParams(AnimFlowStyle flow, AnimFlowDirection init_dir, AnimFlowDirection cur_dir, int delay, int avolume)
        : AnimFlowParams(flow, init_dir, cur_dir)
        , Delay(delay)
        , AudioVolume(avolume)
    {
    }
    ViewAnimateParams(const AnimFlowParams &flow_params, int delay, int avolume)
        : AnimFlowParams(flow_params)
        , Delay(delay)
        , AudioVolume(avolume)
    {
    }
};

// Script API SaveGameSortStyle
enum ScriptSaveGameSortStyle
{
    kScSaveGameSort_None        = 0, // undefined order
    kScSaveGameSort_Number      = 1, // by slot number
    kScSaveGameSort_Time        = 2, // by last write time
    kScSaveGameSort_Description = 3, // by save description
};

// Script API GUIButtonColorStyle
enum ScriptButtonColorStyle
{
    eGUIButtonDefault           = 0,
    eGUIButtonDynamic           = 1,
    eGUIButtonDynamicFlat       = 2
};

// Determines a set of bit-flags for hit-test functions, such as
// GetAtScreenXY and GetAtRoomXY.
enum ScriptHitTestOptions
{
    kHit_Any                    = 0,
    kHit_Interactable           = 0x0001
};

// Determines which order of character turning is chosen when
// both clockwise and counter-clockwise directions are equally short
enum ScriptTurnOrderPriority
{
    kScTurnOrder_Clockwise          = 0, // historically is default
    kScTurnOrder_CounterClockwise   = 1,
    kScTurnOrder_Random             = 2, // cw or ccw, chosen random each time
    kScTurnOrder_FaceDown           = 3, // try to face down (towards player) more
};

// Determines which of the key and text input events are claimed by the active TextBox control
enum ScriptTextBoxClaimStyle
{
    // Any text char, any key code from 32 to 255, Enter/Return and Backspace
    kScTextBoxClaim_Classic         = 0,
    // Only keys that text box handles itself
    kScTextBoxClaim_Handled         = 1,
    // Only text chars that text box handles itself
    kScTextBoxClaim_TextOnly        = 2,
};

enum eScriptSystemOSID
{
    eOS_Unknown = 0,
    eOS_DOS,
    eOS_Win,
    eOS_Linux,
    eOS_Mac,
    eOS_Android,
    eOS_iOS,
    eOS_PSP,
    eOS_Web,
    eOS_FreeBSD,
    eNumOS
};

// Plugin system event IDs;
// must correspond to the declarations in plugin API.
// These event ids are defined as flags to let plugins combine them into
// a flag set when subscribing for events.
enum PluginEventID
{
    kPluginEvt_KeyPress         = 0x00000001,
    kPluginEvt_MouseClick       = 0x00000002,
    kPluginEvt_PostScreenDraw   = 0x00000004,
    kPluginEvt_PreScreenDraw    = 0x00000008,
    kPluginEvt_SaveGame         = 0x00000010,
    kPluginEvt_RestoreGame      = 0x00000020,
    kPluginEvt_PreGUIDraw       = 0x00000040,
    kPluginEvt_LeaveRoom        = 0x00000080,
    kPluginEvt_EnterRoom        = 0x00000100,
    kPluginEvt_TransitionIn     = 0x00000200,
    kPluginEvt_TransitionOut    = 0x00000400,
    kPluginEvt_FinalScreenDraw  = 0x00000800,
    kPluginEvt_TranslateText    = 0x00001000,
    kPluginEvt_ScriptDebug      = 0x00002000,
    // 0x00004000 - unused, was AUDIODECODE, no longer supported
    kPluginEvt_SpriteLoad       = 0x00008000,
    kPluginEvt_PreRender        = 0x00010000,
    kPluginEvt_PreSaveGame      = 0x00020000,
    kPluginEvt_PostRestoreGame  = 0x00040000,
    kPluginEvt_PostRoomDraw     = 0x00080000,
};

// Runtime behavior switches.
// The purpose is differentiating between modern and backwards-compatible behavior
// on a per-operation basis.
enum RuntimeBehaviorSwitch
{
    // Is here to have at least one valid constant
    kRBS_Dummy = 0,
    // CLNUP: remove in AGS 4 (all of the below relate to running pre-3.6.3 versions)
    // Enables smooth transition between two consecutive walk orders
    kRBO_SmoothWalkTransition,
    // Apply text direction for GUI controls (except Labels, where it's always applied)
    kRBO_ApplyGUITextDirection,
    // Apply text alignment for dialog options (and auto-switch when translation changes)
    kRBO_ApplyDialogOptionTextAlignment,
    // Do not auto-translate values of text properties; only translate displayed text
    kRBO_NoTextPropertyAutoTranslate,
    kNum_RBS
};

extern std::array<const char*, kNum_RBS> RBSwitchNames;

// Data format version of the loaded game
// TODO: get rid of this global variable, use one from GameSetupStruct
extern GameDataVersion loaded_game_file_version;

#endif // __AC_RUNTIMEDEFINES_H
