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
#ifndef __AC_PUSHBUTTON_H
#define __AC_PUSHBUTTON_H

#include "gui/newcontrol.h"
#include "util/string.h"

struct MyPushButton : public NewControl
{
    AGS::Common::String text;
    MyPushButton(int xx, int yy, int wi, int hi, const char *tex);
    void draw(Common::Bitmap *ds) override;
    int pressedon(int mx, int my) override;
    int processmessage(int mcode, int wParam, intptr_t ipParam) override;
};

#endif // __AC_PUSHBUTTON_H
