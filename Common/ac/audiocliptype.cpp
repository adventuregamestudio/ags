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

#include "ac/audiocliptype.h"
#include "util/stream.h"

using AGS::Common::Stream;

void AudioClipType::ReadFromFile(Stream *in)
{
    ID = in->ReadInt32();
    ReservedChannels = in->ReadInt32();
    SpeechVolumeFactor = in->ReadInt32();
    CrossfadeSpeed = in->ReadInt32();
    MaxPlaybacks = in->ReadInt32();
}

void AudioClipType::WriteToFile(Stream *out) const
{
    out->WriteInt32(ID);
    out->WriteInt32(ReservedChannels);
    out->WriteInt32(SpeechVolumeFactor);
    out->WriteInt32(CrossfadeSpeed);
    out->WriteInt32(MaxPlaybacks);
}

void AudioClipType::ReadFromSavegame(Common::Stream *in)
{
    SpeechVolumeFactor = in->ReadInt32();
    CrossfadeSpeed = in->ReadInt32();
    Volume = in->ReadInt32();
}

void AudioClipType::WriteToSavegame(Common::Stream *out) const
{
    out->WriteInt32(SpeechVolumeFactor);
    out->WriteInt32(CrossfadeSpeed);
    out->WriteInt32(Volume);
}
