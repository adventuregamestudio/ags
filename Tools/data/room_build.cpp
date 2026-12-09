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
#include "data/room_build.h"
#include <algorithm>
#include "ac/common_defines.h"
#include "data/agfreader.h"
#include "data/sprite_utils.h"
#include "gfx/gfx_def.h"
#include "gfx/image_file.h"
#include "util/file.h"
#include "util/path.h"

using namespace AGS::Common;
using namespace AGS::AGF;

namespace AGS
{
namespace DataUtil
{

//-----------------------------------------------------------------------------
// Game settings
//-----------------------------------------------------------------------------

HError ReadRoomBuildGame(AGFReader &reader, RoomBuildGame &game)
{
    game = {};
    GameSettings opts;
    ReadGameSettings(opts, reader.GetGameRoot());
    game.UniqueID = opts.UniqueID;
    game.DefaultRoomMaskResolution = opts.DefaultRoomMaskResolution;
    game.ColorDepth = static_cast<int>(opts.ColorDepth) * 8;
    std::vector<PaletteEntryData> pal_entries(PAL_SIZE);
    ReadGamePalette(pal_entries, reader.GetGameRoot());
    ConvertGamePalette(pal_entries, game.Palette, game.PalUses);
    ReadCustomPropertySchema(game.PropertySchema, reader.GetGameRoot());

    // The interaction schema: the cursors that create events, in cursor order
    Cursors cursors;
    std::vector<DocElem> cursor_elems;
    cursors.GetAll(reader.GetGameRoot(), cursor_elems);
    for (DocElem elem : cursor_elems)
    {
        if (ValueParser::ReadBool(elem, "CreateEvent"))
            game.InteractionEvents.emplace_back(ValueParser::ReadInt(elem, "ID"),
                                                ValueParser::ReadString(elem, "EventUID"));
    }
    return HError::None();
}

//-----------------------------------------------------------------------------
// Script names
//-----------------------------------------------------------------------------

RoomScriptNames GetRoomScriptNames(const RoomXml &room)
{
    RoomScriptNames names;
    for (const auto &obj : room.Objects)
        if (!obj.ScriptName.IsEmpty())
            names.ObjectNames.push_back(obj.ScriptName);
    for (const auto &hotspot : room.Hotspots)
        if (!hotspot.ScriptName.IsEmpty())
            names.HotspotNames.push_back(hotspot.ScriptName);
    for (const auto &region : room.Regions)
        if (!region.ScriptName.IsEmpty())
            names.RegionNames.push_back(region.ScriptName);
    for (const auto &area : room.WalkableAreas)
        if (!area.ScriptName.IsEmpty())
            names.WalkableAreaNames.push_back(area.ScriptName);
    for (const auto &area : room.WalkBehinds)
        if (!area.ScriptName.IsEmpty())
            names.WalkBehindNames.push_back(area.ScriptName);
    return names;
}

//-----------------------------------------------------------------------------
// Room data
//-----------------------------------------------------------------------------

// Keeps only properties that the game's schema defines, with the schema's spelling of the name
static void SyncWithSchema(std::vector<CustomPropertyValue> &props, const std::vector<CustomPropertySchemaItem> &schema)
{
    std::vector<CustomPropertyValue> synced;
    for (const auto &p : props)
    {
        auto def = std::find_if(schema.begin(), schema.end(), [&p](const CustomPropertySchemaItem &item)
                                { return item.Name.CompareNoCase(p.Name) == 0; });
        if (def != schema.end())
            synced.push_back({def->Name, p.Value});
    }
    props = std::move(synced);
}

static void CompileProperties(const std::vector<CustomPropertyValue> &props, StringIMap &dst)
{
    dst.clear();
    for (const auto &p : props)
        dst[p.Name] = TextProperty(p.Value);
}

// Writes the cursor interaction functions as a table indexed by cursor ID, keeping empty slots
static void ConvertInteractions(const InteractionsXml &inter, const RoomBuildGame &game, ScriptEventHandlers &dst)
{
    dst.SetScriptModule(inter.ScriptModule);
    // Functions of older formats are indexed by cursor ID; find them their event UID
    std::map<String, String> by_uid = inter.ByUID;
    for (const auto &fn : inter.ByIndex)
    {
        for (const auto &evt : game.InteractionEvents)
        {
            if (evt.first == fn.first)
            {
                by_uid.emplace(evt.second, fn.second);
                break;
            }
        }
    }
    if (by_uid.empty())
        return; // no assigned functions, nothing to write

    const auto &events = game.InteractionEvents;
    std::vector<ScriptEventHandler> handlers;
    for (int index = 0, evt = 0; static_cast<size_t>(evt) < events.size(); ++index)
    {
        if (events[evt].first < index)
        {
            ++evt; // out of order; cursors are expected to be sorted by ID
            --index;
        }
        else if (events[evt].first == index)
        {
            auto fn = by_uid.find(events[evt].second);
            handlers.push_back(fn != by_uid.end() ? ScriptEventHandler(fn->second) : ScriptEventHandler());
            ++evt;
        }
        else
        {
            handlers.push_back(ScriptEventHandler()); // empty slot
        }
    }
    dst.SetHandlers(std::move(handlers));
}

// Fixes up the room sources: syncs custom properties with the game's schema, orders the scaling
// range, and adopts a room that comes from another game
static void FixupRoom(RoomXml &room, const RoomBuildGame &game)
{
    SyncWithSchema(room.Properties, game.PropertySchema);
    for (auto &hotspot : room.Hotspots)
        SyncWithSchema(hotspot.Properties, game.PropertySchema);
    for (auto &obj : room.Objects)
        SyncWithSchema(obj.Properties, game.PropertySchema);
    for (auto &region : room.Regions)
        SyncWithSchema(region.Properties, game.PropertySchema);

    for (auto &area : room.WalkableAreas)
    {
        if (area.UseContinuousScaling && area.MaxScalingLevel < area.MinScalingLevel)
            std::swap(area.MaxScalingLevel, area.MinScalingLevel);
    }

    // A room taken from another game gets the game's default mask resolution; LoadRoomImages
    // scales its masks to it
    if (room.GameID != game.UniqueID)
    {
        room.GameID = game.UniqueID;
        room.MaskResolution = game.DefaultRoomMaskResolution;
    }
}

HError ConvertRoomXml(RoomXml room, const RoomBuildGame &game, RoomData &data)
{
    FixupRoom(room, game);

    data = RoomData();
    data.Name = TextProperty(room.Description);
    data.ScriptName = ""; // reserved
    data.MaskResolution = room.MaskResolution;
    data.GameID = room.GameID;
    data.Edges.Bottom = room.BottomEdgeY;
    data.Edges.Left = room.LeftEdgeX;
    data.Edges.Right = room.RightEdgeX;
    data.Edges.Top = room.TopEdgeY;
    data.BackgroundBPP = (room.ColorDepth + 7) / 8;
    data.Width = room.Width;
    data.Height = room.Height;
    data.BgAnimSpeed = room.BackgroundAnimationDelay;
    data.Options.Flags = 0;
    data.Options.PlayerCharOff = !room.ShowPlayerCharacter;
    data.Options.PlayerView = room.PlayerCharacterView;
    if (!room.BackgroundAnimationEnabled)
        data.Options.Flags |= kRoomFlag_BkgFrameLocked;
    data.Options.FaceDirectionRatio = room.FaceDirectionRatio;

    data.Objects.resize(room.Objects.size());
    for (size_t i = 0; i < room.Objects.size(); ++i)
    {
        const auto &obj = room.Objects[i];
        auto &dst = data.Objects[i];
        dst.ID = static_cast<int>(i);
        dst.ScriptName = obj.ScriptName;
        dst.Sprite = obj.Image;
        dst.Transparency = GfxDef::Trans100ToLegacyTrans255(obj.Transparency);
        dst.BlendMode = obj.BlendMode;
        dst.X = obj.StartX;
        dst.Y = obj.StartY;
        dst.Baseline = obj.Baseline;
        dst.Name = TextProperty(obj.DisplayName);
        dst.Flags = (OBJF_ENABLED * obj.Enabled) | (OBJF_VISIBLE * obj.Visible) |
                    (OBJF_USEROOMSCALING * obj.UseRoomAreaScaling) | (OBJF_USEREGIONTINTS * obj.UseRoomAreaLighting) |
                    (OBJF_NOINTERACT * (!obj.Clickable)) | (OBJF_SOLID * obj.Solid);
        dst.BlockingRect = RectWH(obj.BlockingX, obj.BlockingY, obj.BlockingWidth, obj.BlockingHeight);
        dst.GraphicAnchor = obj.GraphicAnchor;
        dst.GraphicOffset = obj.GraphicOffset;
        CompileProperties(obj.Properties, dst.Properties);
        ConvertInteractions(obj.Interactions, game, dst.Interactions);
        dst.GetEvents().SetHandlers(StringMap{{"OnAnyClick", obj.OnAnyClick}, {"OnFrameEvent", obj.OnFrameEvent}});
    }

    data.HotspotCount = static_cast<uint32_t>(std::min<size_t>(room.Hotspots.size(), MAX_ROOM_HOTSPOTS));
    for (uint32_t i = 0; i < data.HotspotCount; ++i)
    {
        const auto &hotspot = room.Hotspots[i];
        auto &dst = data.Hotspots[i];
        dst.ID = static_cast<int>(i);
        dst.Name = TextProperty(hotspot.DisplayName);
        dst.ScriptName = hotspot.ScriptName;
        dst.WalkTo = hotspot.WalkToPoint;
        CompileProperties(hotspot.Properties, dst.Properties);
        ConvertInteractions(hotspot.Interactions, game, dst.Interactions);
        dst.GetEvents().SetHandlers(StringMap{
            {"OnAnyClick", hotspot.OnAnyClick}, {"OnMouseMove", hotspot.OnMouseMove}, {"OnWalkOn", hotspot.OnWalkOn}});
    }

    data.WalkAreaCount = static_cast<uint32_t>(std::min<size_t>(room.WalkableAreas.size(), MAX_WALK_AREAS));
    for (uint32_t i = 0; i < data.WalkAreaCount; ++i)
    {
        const auto &area = room.WalkableAreas[i];
        auto &dst = data.WalkAreas[i];
        dst.ID = static_cast<int>(i);
        dst.ScriptName = area.ScriptName;
        dst.PlayerView = area.AreaSpecificView;
        dst.FaceDirectionRatio = area.FaceDirectionRatio;
        if (area.UseContinuousScaling)
        {
            dst.ScalingFar = area.MinScalingLevel - 100;
            dst.ScalingNear = area.MaxScalingLevel - 100;
        }
        else
        {
            dst.ScalingFar = area.ScalingLevel - 100;
            dst.ScalingNear = NOT_VECTOR_SCALED;
        }
        CompileProperties(area.Properties, dst.Properties);
    }

    data.WalkBehindCount = static_cast<uint32_t>(std::min<size_t>(room.WalkBehinds.size(), MAX_WALK_BEHINDS));
    for (uint32_t i = 0; i < data.WalkBehindCount; ++i)
    {
        data.WalkBehinds[i].ID = static_cast<int>(i);
        data.WalkBehinds[i].ScriptName = room.WalkBehinds[i].ScriptName;
        data.WalkBehinds[i].Baseline = room.WalkBehinds[i].Baseline;
    }

    data.RegionCount = static_cast<uint32_t>(std::min<size_t>(room.Regions.size(), MAX_ROOM_REGIONS));
    for (uint32_t i = 0; i < data.RegionCount; ++i)
    {
        const auto &region = room.Regions[i];
        auto &dst = data.Regions[i];
        dst.ID = static_cast<int>(i);
        dst.ScriptName = region.ScriptName;
        if (region.UseColourTint)
        {
            dst.Tint =
                region.RedTint | (region.GreenTint << 8) | (region.BlueTint << 16) | (region.TintSaturation << 24);
            dst.Light = (region.TintLuminance * 25) / 10;
        }
        else
        {
            dst.Tint = 0;
            dst.Light = region.LightLevel - 100;
        }
        CompileProperties(region.Properties, dst.Properties);
        dst.GetEvents().SetHandlers(StringMap{
            {"OnStanding", region.OnStanding}, {"OnWalksOff", region.OnWalksOff}, {"OnWalksOnto", region.OnWalksOnto}});
    }

    CompileProperties(room.Properties, data.Properties);
    data.GetEvents().SetHandlers(StringMap{
        {"OnAfterFadeIn", room.OnAfterFadeIn},
        {"OnFirstTimeEnter", room.OnFirstTimeEnter},
        {"OnLeave", room.OnLeave},
        {"OnLeaveBottom", room.OnLeaveBottom},
        {"OnLeaveLeft", room.OnLeaveLeft},
        {"OnLeaveRight", room.OnLeaveRight},
        {"OnLeaveTop", room.OnLeaveTop},
        {"OnLoad", room.OnLoad},
        {"OnRepExec", room.OnRepExec},
        {"OnUnload", room.OnUnload},
    });

    // Encoding hint: the room's text is UTF-8
    data.StrOptions["textencoding"] = "65001";
    return HError::None();
}

//-----------------------------------------------------------------------------
// Images
//-----------------------------------------------------------------------------

static HError LoadImageFile(const String &filename, PixelBuffer &image, Palette &pal)
{
    if (!File::IsFile(filename))
        return new Error(String::FromFormat("File not found: %s", filename.GetCStr()));
    image = ImageFile::LoadImage(filename, nullptr, pal.data());
    if (!image)
        return new Error(String::FromFormat("Failed to read image %s", filename.GetCStr()));
    return HError::None();
}

// Scales an 8-bit mask to the given size, taking the nearest pixel
static PixelBuffer ScaleMask(const PixelBuffer &mask, int width, int height)
{
    PixelBuffer scaled(width, height, kPxFmt_Indexed8);
    for (int y = 0; y < height; ++y)
    {
        const uint8_t *src = mask.GetLine(y * mask.GetHeight() / height);
        uint8_t *dst = scaled.GetLine(y);
        for (int x = 0; x < width; ++x)
            dst[x] = src[x * mask.GetWidth() / width];
    }
    return scaled;
}

// Loads an area mask: an 8-bit image whose pixel values are area numbers. Values that no area
// has are cleared to 0. A mask of another size than the given one is scaled to it.
static HError LoadMask(const String &room_dir, const char *name, int max_areas, int width, int height,
                       PixelBuffer &mask, std::vector<String> &warnings)
{
    const String filename = Path::ConcatPaths(room_dir, String::FromFormat("%s.png", name));
    Palette pal;
    HError err = LoadImageFile(filename, mask, pal);
    if (!err)
        return err;
    if (mask.GetFormat() != kPxFmt_Indexed8)
        return new Error(String::FromFormat("%s must be an 8-bit image (indexed palette)", filename.GetCStr()));

    bool invalid = false;
    for (int y = 0; y < mask.GetHeight(); ++y)
    {
        uint8_t *line = mask.GetLine(y);
        for (int x = 0; x < mask.GetWidth(); ++x)
        {
            if (line[x] >= max_areas)
            {
                line[x] = 0;
                invalid = true;
            }
        }
    }
    if (invalid)
        warnings.push_back(String::FromFormat("%s uses colours beyond the first %d palette entries; those pixels "
                                              "were cleared to no area",
                                              filename.GetCStr(), max_areas));
    if (mask.GetWidth() != width || mask.GetHeight() != height)
    {
        warnings.push_back(String::FromFormat("%s is %dx%d; scaled to %dx%d, the size the room's mask resolution needs",
                                              filename.GetCStr(), mask.GetWidth(), mask.GetHeight(), width, height));
        mask = ScaleMask(mask, width, height);
    }
    return HError::None();
}

HError LoadRoomImages(const String &room_dir, const RoomXml &room, const RoomBuildGame &game, RoomData &data,
                      std::vector<String> &warnings)
{
    // Backgrounds: a missing file other than background0.png is skipped. In a 256-colour game a
    // background has the game's colours, and its own in the palette slots for backgrounds.
    data.BgFrames.clear();
    for (int i = 0; i < room.BackgroundCount; ++i)
    {
        const String filename = Path::ConcatPaths(room_dir, String::FromFormat("background%d.png", i));
        if (i > 0 && !File::IsFile(filename))
            continue;
        PixelBuffer image;
        Palette pal, image_pal;
        HError err = LoadImageFile(filename, image, pal);
        if (!err)
            return err;
        RoomBgFrame frame;
        err = ConvertRoomBackgroundForGame(image, &pal, frame.GraphicBuf, image_pal, game.ColorDepth);
        if (!err)
            return new Error(err, String::FromFormat("Failed to convert %s", filename.GetCStr()));
        if (game.ColorDepth == 8)
        {
            Palette frame_pal;
            MergePalettes(frame_pal, game.Palette, image_pal, game.PalUses);
            std::copy(frame_pal.begin(), frame_pal.end(), std::begin(frame.Palette));
        }
        data.BgFrames.push_back(std::move(frame));
    }
    if (data.BgFrames.empty())
        return new Error(
            String::FromFormat("File not found: %s", Path::ConcatPaths(room_dir, "background0.png").GetCStr()));

    data.BgFrameCount = static_cast<uint32_t>(data.BgFrames.size());
    // The room's color depth and palette are those of the first background
    data.BackgroundBPP = data.BgFrames[0].GraphicBuf.GetBytesPerPixel();
    std::copy(std::begin(data.BgFrames[0].Palette), std::end(data.BgFrames[0].Palette), std::begin(data.Palette));

    // Masks: walk-behinds have the room's size, the others
    // are smaller by the mask resolution
    const int width = data.BgFrames[0].GraphicBuf.GetWidth();
    const int height = data.BgFrames[0].GraphicBuf.GetHeight();
    const int mask_res = std::max(data.MaskResolution, 1);
    HError err = LoadMask(room_dir, "hotspots", MAX_ROOM_HOTSPOTS, width / mask_res, height / mask_res,
                          data.HotspotMaskBuf, warnings);
    if (err)
        err = LoadMask(room_dir, "walkbehinds", MAX_WALK_BEHINDS, width, height, data.WalkBehindMaskBuf, warnings);
    if (err)
        err = LoadMask(room_dir, "walkableareas", MAX_WALK_AREAS, width / mask_res, height / mask_res,
                       data.WalkAreaMaskBuf, warnings);
    if (err)
        err = LoadMask(room_dir, "regions", MAX_ROOM_REGIONS, width / mask_res, height / mask_res,
                       data.RegionMaskBuf, warnings);
    return err;
}

void FinishRoomData(RoomData &data)
{
    for (int i = 0; i < MAX_WALK_AREAS; ++i)
    {
        data.WalkAreas[i].Top = data.Height;
        data.WalkAreas[i].Bottom = 0;
    }
    const PixelBuffer &mask = data.WalkAreaMaskBuf;
    for (int x = 0; x < mask.GetWidth(); ++x)
    {
        for (int y = 0; y < mask.GetHeight(); ++y)
        {
            const int area = mask.GetLine(y)[x];
            if (area >= MAX_WALK_AREAS)
                continue;
            data.WalkAreas[area].Top = std::min(data.WalkAreas[area].Top, y);
            data.WalkAreas[area].Bottom = std::max(data.WalkAreas[area].Bottom, y);
        }
    }
}

} // namespace DataUtil
} // namespace AGS
