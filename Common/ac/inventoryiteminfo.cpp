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
#include "ac/inventoryiteminfo.h"
#include "ac/common_defines.h"
#include "util/stream.h"
#include "util/string_utils.h"

using namespace AGS::Common;

/* static */ ScriptEventSchema InventoryItemInfo::_eventSchema = { { { "OnAnyClick", kInventoryEvent_AnyClick } } };

void InventoryItemInfo::RemapOldInteractions()
{
    std::vector<ScriptEventHandler> old_interactions = interactions.GetHandlers();
    std::vector<ScriptEventHandler> new_interactions;
    // this is just for safety, it's supposed to be that large
    old_interactions.resize(NUM_STANDARD_VERBS);
    new_interactions.resize(NUM_STANDARD_VERBS);
    new_interactions[STD_MODE_WALK] = {};
    new_interactions[STD_MODE_LOOK] = old_interactions[0];
    new_interactions[STD_MODE_HAND] = old_interactions[1];
    new_interactions[STD_MODE_TALK] = old_interactions[2];
    new_interactions[STD_MODE_USE] = old_interactions[3];
    // "Other click" event handler is assigned to any other standard interaction
    new_interactions[STD_MODE_PICKUP] = old_interactions[4];
    new_interactions[STD_MODE_CUSTOM1] = old_interactions[4];
    new_interactions[STD_MODE_CUSTOM2] = old_interactions[4];

    interactions.SetScriptModule(_events.GetScriptModule());
    interactions.SetHandlers(std::move(new_interactions));
}

void InventoryItemInfo::ReadFromFile(Stream *in, GameDataVersion game_ver)
{
    name.ReadCount(in, LEGACY_MAX_INVENTORY_NAME_LENGTH);
    in->Seek(3); // alignment padding to int32
    pic = in->ReadInt32();
    cursorPic = in->ReadInt32();
    hotx = in->ReadInt32();
    hoty = in->ReadInt32();
    hotAlign = static_cast<FrameAlignment>(in->ReadInt32()); // since kGameVersion_363_14
    in->Seek(sizeof(int32_t) * 4);                           // reserved
    flags = in->ReadInt8();
    in->Seek(3); // alignment padding to int32

    if (game_ver < kGameVersion_363_10)
    {
        hotAlign = ((hotx == 0) && (hoty == 0)) ? kAlignMiddleCenter : kAlignTopLeft;
    }
}

void InventoryItemInfo::WriteToFile(Stream *out) const
{
    name.WriteCount(out, LEGACY_MAX_INVENTORY_NAME_LENGTH);
    out->WriteByteCount(0, 3); // alignment padding to int32
    out->WriteInt32(pic);
    out->WriteInt32(cursorPic);
    out->WriteInt32(hotx);
    out->WriteInt32(hoty);
    out->WriteInt32(hotAlign);                   // since kGameVersion_363_14
    out->WriteByteCount(0, sizeof(int32_t) * 4); // reserved
    out->WriteInt8(flags);
    out->WriteByteCount(0, 3); // alignment padding to int32
}

void InventoryItemInfo::ReadFromSavegame(Stream *in, InvitemSvgVersion svg_ver)
{
    name = StrUtil::ReadString(in);
    pic = in->ReadInt32();
    cursorPic = in->ReadInt32();
    if (svg_ver >= kInvitemSvgVersion_36304)
    {
        hotx = in->ReadInt16();
        hoty = in->ReadInt16();
    }

    if (svg_ver < kInvitemSvgVersion_36304)
    {
        hotAlign = ((hotx == 0) && (hoty == 0)) ? kAlignMiddleCenter : kAlignTopLeft;
    }
    else
    {
        hotAlign = kAlignTopLeft;
    }

    if (svg_ver >= kInvitemSvgVersion_36314)
    {
        hotAlign = static_cast<FrameAlignment>(in->ReadInt32());
        in->ReadInt32(); // reserved
        in->ReadInt32();
        in->ReadInt32();
    }
}

void InventoryItemInfo::WriteToSavegame(Stream *out) const
{
    StrUtil::WriteString(name, out);
    out->WriteInt32(pic);
    out->WriteInt32(cursorPic);
    // kInvitemSvgVersion_36304
    out->WriteInt16(hotx);
    out->WriteInt16(hoty);
    // kInvitemSvgVersion_36314
    out->WriteInt32(hotAlign);
    out->WriteInt32(0); // reserved
    out->WriteInt32(0);
    out->WriteInt32(0);
}
