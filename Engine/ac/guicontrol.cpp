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
#include <vector>
#include "ac/common.h"
#include "ac/global_gui.h"
#include "ac/gui.h"
#include "ac/guicontrol.h"
#include "ac/mouse.h"
#include "ac/string.h"
#include "debug/debug_log.h"
#include "script/runtimescriptvalue.h"
#include "ac/dynobj/cc_gui.h"
#include "ac/dynobj/cc_guiobject.h"

using namespace AGS::Common;

extern std::vector<ScriptGUI> scrGui;
extern CCGUI ccDynamicGUI;
extern CCGUIObject ccDynamicGUIObject;

GUIObject *GUIControl_GetAtScreenXY(int xx, int yy, int gui_hitoptions, int ctrl_hitoptions)
{
    int guinum = GetGUIAt(xx, yy, gui_hitoptions);
    if (guinum == -1)
        return nullptr;

    data_to_game_coords(&xx, &yy);
    int toret = guis[guinum].FindControlAt(xx, yy, 0, (ctrl_hitoptions & kHit_Interactable));
    if (toret < 0)
        return nullptr;

    return guis[guinum].GetControl(toret);
}

GUIObject *GUIControl_GetAtScreenXY2(int x, int y)
{
    // NOTE: historically GUIControl.GetAtScreenXY did not require controls to be clickable (only guis)
    return GUIControl_GetAtScreenXY(x, y, kHit_Interactable, kHit_Any);
}

int GUIControl_GetVisible(GUIObject *guio) {
  return guio->IsVisible();
}

void GUIControl_SetVisible(GUIObject *guio, int visible) 
{
  const bool on = visible != 0;
  if (on != guio->IsVisible())
  {
    guio->SetVisible(on);
  }
}

int GUIControl_GetClickable(GUIObject *guio) {
  if (guio->IsClickable())
    return 1;
  return 0;
}

void GUIControl_SetClickable(GUIObject *guio, int enabled) {
  const bool on = enabled != 0;
  if (on != guio->IsClickable())
  {
    guio->SetClickable(on);
  }
}

int GUIControl_GetEnabled(GUIObject *guio) {
  return guio->IsEnabled() ? 1 : 0;
}

void GUIControl_SetEnabled(GUIObject *guio, int enabled) {
  const bool on = enabled != 0;
  if (on != guio->IsEnabled())
  {
    guio->SetEnabled(on);
  }
}


int GUIControl_GetID(GUIObject *guio) {
  return guio->GetID();
}

const char *GUIControl_GetScriptName(GUIObject *guio)
{
    return CreateNewScriptString(guio->GetName());
}

ScriptGUI* GUIControl_GetOwningGUI(GUIObject *guio) {
  return &scrGui[guio->GetParentID()];
}

GUIButton* GUIControl_GetAsButton(GUIObject *guio) {
  if (guis[guio->GetParentID()].GetControlType(guio->GetID()) != kGUIButton)
    return nullptr;

  return (GUIButton*)guio;
}

GUIInvWindow* GUIControl_GetAsInvWindow(GUIObject *guio) {
  if (guis[guio->GetParentID()].GetControlType(guio->GetID()) != kGUIInvWindow)
    return nullptr;

  return (GUIInvWindow*)guio;
}

GUILabel* GUIControl_GetAsLabel(GUIObject *guio) {
  if (guis[guio->GetParentID()].GetControlType(guio->GetID()) != kGUILabel)
    return nullptr;

  return (GUILabel*)guio;
}

GUIListBox* GUIControl_GetAsListBox(GUIObject *guio) {
  if (guis[guio->GetParentID()].GetControlType(guio->GetID()) != kGUIListBox)
    return nullptr;

  return (GUIListBox*)guio;
}

GUISlider* GUIControl_GetAsSlider(GUIObject *guio) {
  if (guis[guio->GetParentID()].GetControlType(guio->GetID()) != kGUISlider)
    return nullptr;

  return (GUISlider*)guio;
}

GUITextBox* GUIControl_GetAsTextBox(GUIObject *guio) {
  if (guis[guio->GetParentID()].GetControlType(guio->GetID()) != kGUITextBox)
    return nullptr;

  return (GUITextBox*)guio;
}

int GUIControl_GetX(GUIObject *guio) {
  return game_to_data_coord(guio->GetX());
}

void GUIControl_SetX(GUIObject *guio, int xx) {
  guio->SetX(data_to_game_coord(xx));
}

int GUIControl_GetY(GUIObject *guio) {
  return game_to_data_coord(guio->GetY());
}

void GUIControl_SetY(GUIObject *guio, int yy) {
  guio->SetY(data_to_game_coord(yy));
}

int GUIControl_GetZOrder(GUIObject *guio)
{
    return guio->GetZOrder();
}

void GUIControl_SetZOrder(GUIObject *guio, int zorder)
{
    guis[guio->GetParentID()].SetControlZOrder(guio->GetID(), zorder);
}

void GUIControl_SetPosition(GUIObject *guio, int xx, int yy) {
  GUIControl_SetX(guio, xx);
  GUIControl_SetY(guio, yy);
}


int GUIControl_GetWidth(GUIObject *guio) {
  return game_to_data_coord(guio->GetWidth());
}

void GUIControl_SetWidth(GUIObject *guio, int newwid) {
  guio->SetWidth(data_to_game_coord(newwid));
}

int GUIControl_GetHeight(GUIObject *guio) {
  return game_to_data_coord(guio->GetHeight());
}

void GUIControl_SetHeight(GUIObject *guio, int newhit) {
  guio->SetHeight(data_to_game_coord(newhit));
}

void GUIControl_SetSize(GUIObject *guio, int newwid, int newhit) {
  if ((newwid < 2) || (newhit < 2))
    quit("!SetGUIObjectSize: new size is too small (must be at least 2x2)");

  debug_script_log("SetGUIObject %d,%d size %d,%d", guio->GetParentID(), guio->GetID(), newwid, newhit);
  GUIControl_SetWidth(guio, newwid);
  GUIControl_SetHeight(guio, newhit);
}

void GUIControl_SendToBack(GUIObject *guio) {
  guis[guio->GetParentID()].SendControlToBack(guio->GetID());
}

void GUIControl_BringToFront(GUIObject *guio) {
  guis[guio->GetParentID()].BringControlToFront(guio->GetID());
}

int GUIControl_GetBackgroundColor(GUIObject *guio)
{
    return guio->GetBackColor();
}

void GUIControl_SetBackgroundColor(GUIObject *guio, int color)
{
    guio->SetBackColor(color);
}

int GUIControl_GetBorderColor(GUIObject *guio)
{
    return guio->GetBorderColor();
}

void GUIControl_SetBorderColor(GUIObject *guio, int color)
{
    guio->SetBorderColor(color);
}

int GUIControl_GetBorderWidth(GUIObject *guio)
{
    return guio->GetBorderWidth();
}

void GUIControl_SetBorderWidth(GUIObject *guio, int size)
{
    guio->SetBorderWidth(size);
}

int GUIControl_GetPaddingX(GUIObject *guio)
{
    return guio->GetPaddingX();
}

void GUIControl_SetPaddingX(GUIObject *guio, int padding)
{
    guio->SetPaddingX(padding);
}

int GUIControl_GetPaddingY(GUIObject *guio)
{
    return guio->GetPaddingY();
}

void GUIControl_SetPaddingY(GUIObject *guio, int padding)
{
    guio->SetPaddingY(padding);
}

bool GUIControl_GetShowBorder(GUIObject *guio)
{
    return guio->IsShowBorder();
}

void GUIControl_SetShowBorder(GUIObject *guio, bool on)
{
    guio->SetShowBorder(on);
}

bool GUIControl_GetSolidBackground(GUIObject *guio)
{
    return guio->IsSolidBackground();
}

void GUIControl_SetSolidBackground(GUIObject *guio, bool on)
{
    guio->SetSolidBackground(on);
}

bool GUIControl_GetTranslated(GUIObject *guio)
{
    return guio->IsTranslated();
}

void GUIControl_SetTranslated(GUIObject *guio, bool is_translated)
{
    guio->SetTranslated(is_translated);
}

int GUIControl_GetTransparency(GUIObject *guio) {
    return GfxDef::LegacyTrans255ToTrans100(guio->GetTransparency());
}

void GUIControl_SetTransparency(GUIObject *guio, int trans) {
    if ((trans < 0) || (trans > 100))
        quit("!SetGUITransparency: transparency value must be between 0 and 100");
    guio->SetTransparency(GfxDef::Trans100ToLegacyTrans255(trans));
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


GUIObject *GUIControl_GetByName(const char *name)
{
    return static_cast<GUIObject*>(ccGetScriptObjectAddress(name, ccDynamicGUIObject.GetType()));
}


RuntimeScriptValue Sc_GUIControl_GetByName(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_OBJ_POBJ(GUIObject, ccDynamicGUIObject, GUIControl_GetByName, const char);
}

// void (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_BringToFront(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID(GUIObject, GUIControl_BringToFront);
}

RuntimeScriptValue Sc_GUIControl_GetAtScreenXY2(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_OBJ_PINT2(GUIObject, ccDynamicGUIObject, GUIControl_GetAtScreenXY2);
}

RuntimeScriptValue Sc_GUIControl_GetAtScreenXY(const RuntimeScriptValue *params, int32_t param_count)
{
    API_SCALL_OBJ_PINT4(GUIObject, ccDynamicGUIObject, GUIControl_GetAtScreenXY);
}

// void (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_SendToBack(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID(GUIObject, GUIControl_SendToBack);
}

// void (GUIObject *guio, int xx, int yy)
RuntimeScriptValue Sc_GUIControl_SetPosition(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT2(GUIObject, GUIControl_SetPosition);
}

// void (GUIObject *guio, int newwid, int newhit)
RuntimeScriptValue Sc_GUIControl_SetSize(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT2(GUIObject, GUIControl_SetSize);
}

// GUIButton* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetAsButton(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, GUIButton, ccDynamicGUIObject, GUIControl_GetAsButton);
}

// GUIInvWindow* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetAsInvWindow(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, GUIInvWindow, ccDynamicGUIObject, GUIControl_GetAsInvWindow);
}

// GUILabel* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetAsLabel(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, GUILabel, ccDynamicGUIObject, GUIControl_GetAsLabel);
}

// GUIListBox* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetAsListBox(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, GUIListBox, ccDynamicGUIObject, GUIControl_GetAsListBox);
}

// GUISlider* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetAsSlider(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, GUISlider, ccDynamicGUIObject, GUIControl_GetAsSlider);
}

// GUITextBox* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetAsTextBox(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, GUITextBox, ccDynamicGUIObject, GUIControl_GetAsTextBox);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetClickable(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetClickable);
}

// void (GUIObject *guio, int enabled)
RuntimeScriptValue Sc_GUIControl_SetClickable(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetClickable);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetEnabled(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetEnabled);
}

// void (GUIObject *guio, int enabled)
RuntimeScriptValue Sc_GUIControl_SetEnabled(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetEnabled);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetHeight(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetHeight);
}

// void (GUIObject *guio, int newhit)
RuntimeScriptValue Sc_GUIControl_SetHeight(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetHeight);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetID(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetID);
}

RuntimeScriptValue Sc_GUIControl_GetScriptName(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, const char, myScriptStringImpl, GUIControl_GetScriptName);
}

// ScriptGUI* (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetOwningGUI(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_OBJ(GUIObject, ScriptGUI, ccDynamicGUI, GUIControl_GetOwningGUI);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetVisible(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetVisible);
}

// void (GUIObject *guio, int visible)
RuntimeScriptValue Sc_GUIControl_SetVisible(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetVisible);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetWidth(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetWidth);
}

// void (GUIObject *guio, int newwid)
RuntimeScriptValue Sc_GUIControl_SetWidth(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetWidth);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetX(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetX);
}

// void (GUIObject *guio, int xx)
RuntimeScriptValue Sc_GUIControl_SetX(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetX);
}

// int (GUIObject *guio)
RuntimeScriptValue Sc_GUIControl_GetY(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetY);
}

// void (GUIObject *guio, int yy)
RuntimeScriptValue Sc_GUIControl_SetY(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetY);
}

RuntimeScriptValue Sc_GUIControl_GetZOrder(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetZOrder);
}

RuntimeScriptValue Sc_GUIControl_SetZOrder(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetZOrder);
}

RuntimeScriptValue Sc_GUIControl_GetTranslated(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_BOOL(GUIObject, GUIControl_GetTranslated);
}

RuntimeScriptValue Sc_GUIControl_SetTranslated(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PBOOL(GUIObject, GUIControl_SetTranslated);
}

RuntimeScriptValue Sc_GUIControl_GetTransparency(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetTransparency);
}

RuntimeScriptValue Sc_GUIControl_SetTransparency(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetTransparency);
}

RuntimeScriptValue Sc_GUIControl_GetBackgroundColor(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetBackgroundColor);
}

RuntimeScriptValue Sc_GUIControl_SetBackgroundColor(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetBackgroundColor);
}

RuntimeScriptValue Sc_GUIControl_GetBorderColor(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetBorderColor);
}

RuntimeScriptValue Sc_GUIControl_SetBorderColor(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetBorderColor);
}

RuntimeScriptValue Sc_GUIControl_GetBorderWidth(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetBorderWidth);
}

RuntimeScriptValue Sc_GUIControl_SetBorderWidth(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetBorderWidth);
}

RuntimeScriptValue Sc_GUIControl_GetPaddingX(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetPaddingX);
}

RuntimeScriptValue Sc_GUIControl_SetPaddingX(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetPaddingX);
}

RuntimeScriptValue Sc_GUIControl_GetPaddingY(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_INT(GUIObject, GUIControl_GetPaddingY);
}

RuntimeScriptValue Sc_GUIControl_SetPaddingY(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PINT(GUIObject, GUIControl_SetPaddingY);
}

RuntimeScriptValue Sc_GUIControl_GetShowBorder(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_BOOL(GUIObject, GUIControl_GetShowBorder);
}

RuntimeScriptValue Sc_GUIControl_SetShowBorder(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PBOOL(GUIObject, GUIControl_SetShowBorder);
}

RuntimeScriptValue Sc_GUIControl_GetSolidBackground(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_BOOL(GUIObject, GUIControl_GetSolidBackground);
}

RuntimeScriptValue Sc_GUIControl_SetSolidBackground(void *self, const RuntimeScriptValue *params, int32_t param_count)
{
    API_OBJCALL_VOID_PBOOL(GUIObject, GUIControl_SetSolidBackground);
}


void RegisterGUIControlAPI()
{
    ScFnRegister guicontrol_api[] = {
        { "GUIControl::GetAtScreenXY^2",  API_FN_PAIR(GUIControl_GetAtScreenXY2) },
        { "GUIControl::GetAtScreenXY^4",  API_FN_PAIR(GUIControl_GetAtScreenXY) },
        { "GUIControl::GetByName",        API_FN_PAIR(GUIControl_GetByName) },

        { "GUIControl::BringToFront^0",   API_FN_PAIR(GUIControl_BringToFront) },
        { "GUIControl::SendToBack^0",     API_FN_PAIR(GUIControl_SendToBack) },
        { "GUIControl::SetPosition^2",    API_FN_PAIR(GUIControl_SetPosition) },
        { "GUIControl::SetSize^2",        API_FN_PAIR(GUIControl_SetSize) },
        { "GUIControl::get_AsButton",     API_FN_PAIR(GUIControl_GetAsButton) },
        { "GUIControl::get_AsInvWindow",  API_FN_PAIR(GUIControl_GetAsInvWindow) },
        { "GUIControl::get_AsLabel",      API_FN_PAIR(GUIControl_GetAsLabel) },
        { "GUIControl::get_AsListBox",    API_FN_PAIR(GUIControl_GetAsListBox) },
        { "GUIControl::get_AsSlider",     API_FN_PAIR(GUIControl_GetAsSlider) },
        { "GUIControl::get_AsTextBox",    API_FN_PAIR(GUIControl_GetAsTextBox) },
        { "GUIControl::get_Clickable",    API_FN_PAIR(GUIControl_GetClickable) },
        { "GUIControl::set_Clickable",    API_FN_PAIR(GUIControl_SetClickable) },
        { "GUIControl::get_Enabled",      API_FN_PAIR(GUIControl_GetEnabled) },
        { "GUIControl::set_Enabled",      API_FN_PAIR(GUIControl_SetEnabled) },
        { "GUIControl::get_Height",       API_FN_PAIR(GUIControl_GetHeight) },
        { "GUIControl::set_Height",       API_FN_PAIR(GUIControl_SetHeight) },
        { "GUIControl::get_ID",           API_FN_PAIR(GUIControl_GetID) },
        { "GUIControl::get_OwningGUI",    API_FN_PAIR(GUIControl_GetOwningGUI) },
        { "GUIControl::get_ScriptName",   API_FN_PAIR(GUIControl_GetScriptName) },
        { "GUIControl::get_Visible",      API_FN_PAIR(GUIControl_GetVisible) },
        { "GUIControl::set_Visible",      API_FN_PAIR(GUIControl_SetVisible) },
        { "GUIControl::get_Width",        API_FN_PAIR(GUIControl_GetWidth) },
        { "GUIControl::set_Width",        API_FN_PAIR(GUIControl_SetWidth) },
        { "GUIControl::get_X",            API_FN_PAIR(GUIControl_GetX) },
        { "GUIControl::set_X",            API_FN_PAIR(GUIControl_SetX) },
        { "GUIControl::get_Y",            API_FN_PAIR(GUIControl_GetY) },
        { "GUIControl::set_Y",            API_FN_PAIR(GUIControl_SetY) },
        { "GUIControl::get_ZOrder",       API_FN_PAIR(GUIControl_GetZOrder) },
        { "GUIControl::set_ZOrder",       API_FN_PAIR(GUIControl_SetZOrder) },
        { "GUIControl::get_Translated",   API_FN_PAIR(GUIControl_GetTranslated) },
        { "GUIControl::set_Translated",   API_FN_PAIR(GUIControl_SetTranslated) },
        { "GUIControl::get_Transparency", API_FN_PAIR(GUIControl_GetTransparency) },
        { "GUIControl::set_Transparency", API_FN_PAIR(GUIControl_SetTransparency) },

        { "GUIControl::get_BackgroundColor", API_FN_PAIR(GUIControl_GetBackgroundColor) },
        { "GUIControl::set_BackgroundColor", API_FN_PAIR(GUIControl_SetBackgroundColor) },
        { "GUIControl::get_BorderColor",  API_FN_PAIR(GUIControl_GetBorderColor) },
        { "GUIControl::set_BorderColor",  API_FN_PAIR(GUIControl_SetBorderColor) },
        { "GUIControl::get_BorderWidth",  API_FN_PAIR(GUIControl_GetBorderWidth) },
        { "GUIControl::set_BorderWidth",  API_FN_PAIR(GUIControl_SetBorderWidth) },
        { "GUIControl::get_PaddingX",     API_FN_PAIR(GUIControl_GetPaddingX) },
        { "GUIControl::set_PaddingX",     API_FN_PAIR(GUIControl_SetPaddingX) },
        { "GUIControl::get_PaddingY",     API_FN_PAIR(GUIControl_GetPaddingY) },
        { "GUIControl::set_PaddingY",     API_FN_PAIR(GUIControl_SetPaddingY) },
        { "GUIControl::get_ShowBorder",   API_FN_PAIR(GUIControl_GetShowBorder) },
        { "GUIControl::set_ShowBorder",   API_FN_PAIR(GUIControl_SetShowBorder) },
        { "GUIControl::get_SolidBackground",  API_FN_PAIR(GUIControl_GetSolidBackground) },
        { "GUIControl::set_SolidBackground",  API_FN_PAIR(GUIControl_SetSolidBackground) },
    };

    ccAddExternalFunctions(guicontrol_api);
}
