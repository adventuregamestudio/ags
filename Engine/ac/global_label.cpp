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

#include "ac/global_label.h"
#include "ac/common.h"
#include "ac/gamesetupstruct.h"
#include "ac/gui.h"
#include "ac/label.h"
#include "ac/string.h"

using namespace AGS::Common;

extern GameSetupStruct game;

void SetLabelColor(int guin,int objn, int colr) {
    if ((guin<0) || (guin>=game.numgui))
        quit("!SetLabelColor: invalid GUI number");
    if ((objn<0) || (objn>=guis[guin].GetControlCount()))
        quit("!SetLabelColor: invalid object number");
    if (guis[guin].GetControlType(objn)!=kGUILabel)
        quit("!SetLabelColor: specified control is not a label");

    GUILabel*guil=(GUILabel*)guis[guin].GetControl(objn);
    Label_SetTextColor(guil, colr);
}

void SetLabelText(int guin,int objn, const char*newtx) {
    VALIDATE_STRING(newtx);
    if ((guin<0) || (guin>=game.numgui)) quit("!SetLabelText: invalid GUI number");
    if ((objn<0) || (objn>=guis[guin].GetControlCount())) quit("!SetLabelTexT: invalid object number");
    if (guis[guin].GetControlType(objn)!=kGUILabel)
        quit("!SetLabelText: specified control is not a label");

    GUILabel*guil=(GUILabel*)guis[guin].GetControl(objn);
    Label_SetText(guil, newtx);
}

void SetLabelFont(int guin,int objn, int fontnum) {

    if ((guin<0) || (guin>=game.numgui)) quit("!SetLabelFont: invalid GUI number");
    if ((objn<0) || (objn>=guis[guin].GetControlCount())) quit("!SetLabelFont: invalid object number");
    if (guis[guin].GetControlType(objn)!=kGUILabel)
        quit("!SetLabelFont: specified control is not a label");

    GUILabel*guil=(GUILabel*)guis[guin].GetControl(objn);
    Label_SetFont(guil, fontnum);
}
