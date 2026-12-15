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
#ifndef __AC_AUDIOCLIPTYPE_H
#define __AC_AUDIOCLIPTYPE_H

#include "platform/types.h"

// Forward declaration
namespace AGS { namespace Common { class Stream; } }
using namespace AGS; // FIXME later

struct AudioClipType
{
    int ID = 0;
    // How many channels are exclusively reserved for this type
    int ReservedChannels = 0;
    // How many playbacks of this type are allowed to play simultaneously
    int MaxPlaybacks = 0;
    // Extra factor, in percents, auto-applied when there's a speech voice-over playing
    int SpeechVolumeFactor = 100;
    int CrossfadeSpeed = 0;
    // Base volume factor, in percents, modifies this type's clip volume during playback;
    // currently not serialized in game data, only changed at runtime and written to saves
    int Volume = 100;

    void ReadFromFile(Common::Stream *in);
    void WriteToFile(Common::Stream *out) const;
    void ReadFromSavegame(Common::Stream *in);
    void WriteToSavegame(Common::Stream *out) const;
};

#endif // __AC_AUDIOCLIPTYPE_H
