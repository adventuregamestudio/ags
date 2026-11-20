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
#include "gui/mytextbox.h"
#include <stdio.h>
#include <string.h>
#include "ac/keycode.h"
#include "font/fonts.h"
#include "gfx/bitmap.h"
#include "gui/guidialogdefines.h"
#include "gui/guimain.h"
#include "util/string_compat.h"

using namespace AGS::Common;

extern int windowbackgroundcolor;
extern int cbuttfont;

MyTextBox::MyTextBox(int xx, int yy, int wii, const char *tee, int textheight_)
{
    x = xx;
    y = yy;
    wid = wii;
    text = tee;

    textheight = textheight_;
    hit = textheight + 1;
}

void MyTextBox::draw(Bitmap *ds)
{
    ds->SetClip(RectWH(x, y, wid + 1, hit + 1));
    color_t draw_color = GUI::GetStandardColorForBitmap(windowbackgroundcolor);
    ds->FillRect(Rect(x, y, x + wid, y + hit), draw_color);
    draw_color = GUI::GetStandardColorForBitmap(0);
    ds->DrawRect(Rect(x, y, x + wid, y + hit), draw_color);
    color_t text_color = GUI::GetStandardColorForBitmap(0);
    wouttextxy(ds, x + 2, y + 1, cbuttfont, text_color, text.GetCStr());

    char tbu[2] = "_";
    wouttextxy(ds, x + 2 + get_text_width(text.GetCStr(), cbuttfont), y + 1, cbuttfont, text_color, tbu);
    ds->ResetClip();
}

int MyTextBox::pressedon(int /*mx*/, int /*my*/)
{
    return 0;
}

int MyTextBox::processmessage(int mcode, int wParam, intptr_t ipParam)
{
    if (mcode == CTB_SETTEXT)
    {
        text = (const char *)ipParam;
        needredraw = 1;
    }
    else if (mcode == CTB_GETTEXT)
    {
        ags_strncpy_s((char *)ipParam, GUI_GETTEXT_BUFFER_LEN, text.GetCStr(), text.GetLength());
    }
    else if (mcode == CTB_KEYPRESS)
    {
        // NOTE: this deprecated control does not support UTF-8
        int key = wParam;
        int uchar = static_cast<int>(ipParam);
        if (key == eAGSKeyCodeBackspace)
        {
            text.ClipRight(1);
            drawandmouse();
            return 0;
        }

        if (uchar == 0)
            return 0; // not a textual event
        if ((uchar >= 128) && (!font_supports_extended_characters(cbuttfont)))
            return 0; // unsupported letter
        if (get_text_width(text.GetCStr(), cbuttfont) >= wid - 5)
            return 0; // not enough control space
        text.AppendChar(uchar);
        drawandmouse();
    }
    else
    {
        return -1;
    }

    return 0;
}
