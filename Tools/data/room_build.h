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
//
// Building a room file from the room sources of an AGS 4 project
// (Rooms/<n>/: data.xml, background and mask PNGs): the sources are read,
// fixed up and converted to room data, which is written as a room file.
//
//=============================================================================
#ifndef __AGS_TOOL_DATA__ROOM_BUILD_H
#define __AGS_TOOL_DATA__ROOM_BUILD_H

#include <array>
#include <utility>
#include <vector>
#include "data/room_utils.h"
#include "data/room_xml.h"
#include "game/roomdata.h"
#include "util/error.h"
#include "util/string.h"

namespace AGS
{
namespace AGF
{
class AGFReader;
}

namespace DataUtil
{

// What building a room needs from the game project
struct RoomBuildGame
{
    int UniqueID = 0;
    int DefaultRoomMaskResolution = 1;
    int ColorDepth = 32; // in bits
    // The game palette and the use of its slots, for the backgrounds of 256-colour games
    Common::Palette Palette = {};
    std::array<PaletteColourType, PAL_SIZE> PalUses = {};
    // Cursor interaction events: cursor ID and event UID,
    // for every cursor that creates an event, in cursor order
    std::vector<std::pair<int, String>> InteractionEvents;
    std::vector<CustomPropertySchemaItem> PropertySchema;
};

// Reads the game settings that building a room needs from Game.agf
Common::HError ReadRoomBuildGame(AGF::AGFReader &reader, RoomBuildGame &game);

// Collects the names that the room script header declares
RoomScriptNames GetRoomScriptNames(const RoomXml &room);

// Fills room data from the room sources, without images and script, after fixing up the sources.
Common::HError ConvertRoomXml(RoomXml room, const RoomBuildGame &game, Common::RoomData &data);

// Loads the background images and area masks from the room directory into room data, which
// ConvertRoomXml has filled: the masks are scaled to the room data's mask resolution
Common::HError LoadRoomImages(const String &room_dir, const RoomXml &room, const RoomBuildGame &game,
                              Common::RoomData &data, std::vector<String> &warnings);

// Last steps before writing: calculates the walkable areas' top and bottom lines
void FinishRoomData(Common::RoomData &data);

} // namespace DataUtil
} // namespace AGS

#endif // __AGS_TOOL_DATA__ROOM_BUILD_H
