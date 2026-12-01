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
#include "ac/common.h"
#include "ac/draw.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/global_palette.h"
#include "util/wgt2allg.h"

using namespace AGS::Common;

extern GameSetupStruct game;
extern RGB palette[256];

void CyclePalette(int strt,int eend) {
    // Any non-8-bit game must invalidate screen since the palette changes
    // the effect of the drawing operations
    // FIXME: this is likely wrong, it should also/instead test the graphic driver capabilities?
    if (game.color_depth > 1)
        invalidate_screen();

    if ((strt < 0) || (strt > 255) || (eend < 0) || (eend > 255))
        quit("!CyclePalette: start and end must be 0-255");

    if (eend > strt) {
        // forwards
        PaletteOp::Rotate(palette, strt, eend, true);
        set_palette_range(palette, strt, eend, 0);
    }
    else {
        // backwards
        PaletteOp::Rotate(palette, eend, strt, false);
        set_palette_range(palette, eend, strt, 0);
    }

}
void SetPalRGB(int inndx,int rr,int gg,int bb) {
    if (game.color_depth > 1)
        invalidate_screen();

    PaletteOp::SetRGB(palette, inndx, rr, gg, bb);
    set_palette_range(palette, inndx, inndx, 0);
}

void UpdatePalette() {
    if (game.color_depth > 1)
        invalidate_screen();

    if (!play.fast_forward)  
        setpal();
}
