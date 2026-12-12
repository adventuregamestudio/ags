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
#ifndef __AC_LIPSYNC_H
#define __AC_LIPSYNC_H

#include <vector>
#include "util/string.h"

struct SpeechLipSyncLine
{
    AGS::Common::String filename;
    std::vector<int> endtimeoffs;
    std::vector<short> frame;
    short numPhonemes;
};

namespace AGS
{
namespace Engine
{
// Replaces the lip-sync lines with the ones from the "syncdata.dat" of the voice pack in use
// (none if the pack has no such file)
void LoadLipsyncData();
} // namespace Engine
} // namespace AGS

#endif // __AC_LIPSYNC_H
