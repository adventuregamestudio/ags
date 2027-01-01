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
#include <stdio.h>
#include <algorithm>
#include <cmath>
#include <utility>
#include "aastr.h"
#include "ac/common.h"
#include "util/compress.h"
#include "ac/view.h"
#include "ac/characterextras.h"
#include "ac/characterinfo.h"
#include "ac/display.h"
#include "ac/draw.h"
#include "ac/draw_software.h"
#include "ac/game.h"
#include "ac/gamesetup.h"
#include "ac/gamesetupstruct.h"
#include "ac/gamestate.h"
#include "ac/global_game.h"
#include "ac/global_gui.h"
#include "ac/gui.h"
#include "ac/mouse.h"
#include "ac/movelist.h"
#include "ac/overlay.h"
#include "ac/region.h"
#include "ac/roomobject.h"
#include "ac/roomstatus.h"
#include "ac/runtime_defines.h"
#include "ac/screenoverlay.h"
#include "ac/string.h"
#include "ac/sys_events.h"
#include "ac/system.h"
#include "ac/viewframe.h"
#include "ac/walkablearea.h"
#include "ac/walkbehind.h"
#include "ac/dynobj/scriptsystem.h"
#include "debug/debugger.h"
#include "debug/debug_log.h"
#include "font/fonts.h"
#include "gui/guimain.h"
#include "gui/guicontrol.h"
#include "platform/platform.h"
#include "platform/base/agsplatformdriver.h"
#include "plugin/plugin_engine.h"
#include "ac/spritecache.h"
#include "gfx/gfx_util.h"
#include "gfx/graphicsdriver.h"
#include "gfx/ali3dexception.h"
#include "gfx/blender.h"
#include "main/game_run.h"
#include "util/delegate.h"
#include "util/wgt2allg.h"

using namespace AGS::Common;
using namespace AGS::Engine;

extern GameSetupStruct game;
extern ScriptSystem scsystem;
extern AGSPlatformDriver *platform;
extern RoomStruct thisroom;
extern SpriteCache spriteset;
extern RoomStatus*croom;
extern EnterNewRoomState in_new_room;
extern bool in_room_transition;
extern RoomObject*objs;
extern std::vector<ViewStruct> views;
extern int displayed_room;
extern CharacterInfo*playerchar;
extern int eip_guinum;
extern int cur_mode,cur_cursor;
extern int mouse_hotx, mouse_hoty;
extern int bg_just_changed;


// SpriteNotifyControl is used to report dynamic sprite change (or deletion)
// to all of its users. This report is done two ways:
// 1. By resetting a "notification mark", which is simply a shared integer
// holding sprite's ID. When it's reset to "invalid value" that signifies
// that the sprite just got edited or removed.
// 2. By broadcasting a "sprite updated" event through the delegate object.
struct SpriteNotifyControl
{
    ObjectDelegate<ISpriteUser, sprkey_t> SpriteUpdated;
    std::shared_ptr<uint32_t> NotifyMark;

    SpriteNotifyControl(uint32_t sprite_id)
        : NotifyMark(new uint32_t(sprite_id)) { }

    SpriteNotifyControl(std::shared_ptr<uint32_t> notify_mark)
        : NotifyMark(notify_mark) { }
};

// TODO: refactor the draw unit into a virtual interface with
// two implementations: for software and video-texture render,
// instead of checking whether the current method is "software".
struct DrawState
{
    // Whether we should use software rendering methods
    // (aka raw draw), as opposed to video texture transform & fx
    bool SoftwareRender = false;
    // Whether we should redraw whole game screen each frame
    bool FullFrameRedraw = false;
    // Walk-behinds representation
    WalkBehindMethodEnum WalkBehindMethod = DrawAsSeparateSprite;

    // The base of DrawIndex range that may be allocated to dynamically
    // created objects; set after initing static game objects.
    uint32_t FixedDrawIndexBase = 0u;
    // Next allocated DrawIndex index
    uint32_t NextDrawIndex = 0u;

    // A map of "control blocks" per each sprite which is used when preparing
    // object textures. "Control block" contains ......... fixme
    // an integer which lets to check whether the object texture is in sync
    // with the sprite. When the dynamic sprite is updated or deleted,
    // the control block is marked as invalid and removed from the map;
    // but certain objects may keep the shared ptr to the old block with
    // "invalid" mark, thus they know that they must reset their texture.
    //
    // TODO: investigate an alternative of having a equivalent of
    // "shared texture" with sprite ID ref in Software renderer too,
    // which would allow to use same method of testing DDB ID for both
    // kinds of renderers, thus saving on 1 extra notification mechanism.
    std::unordered_map<sprkey_t, SpriteNotifyControl>
        SpriteNotifyMap;
};

DrawState drawstate;
RGB palette[256];
COLOR_MAP maincoltable;

IGraphicsDriver *gfxDriver = nullptr;
IDriverDependantBitmap *blankImage = nullptr;
IDriverDependantBitmap *blankSidebarImage = nullptr;

// ObjTexture is a helper struct that pairs a raw bitmap with
// a renderer's texture and an optional position
struct ObjTexture
{
    // Sprite ID
    uint32_t SpriteID = UINT32_MAX;
    // DrawIndex is a persistent arbitrary number allocated for the drawable object,
    // that is used to resolve z-sorting in case of equal z;
    // this is meant to keep object's sorting order fixed, and avoid random sorting
    // swaps when the list of objects changes.
    uint32_t DrawIndex = 0u;
    // Raw bitmap; used for software render mode,
    // or when particular object types require generated image.
    std::unique_ptr<Bitmap> Bmp;
    // Intermediate raw bitmaps; used in software render mode
    // when the bitmap must pass multiple transformations.
    std::unique_ptr<Bitmap> TempBmp[2];
    // Corresponding texture, created by renderer
    IDriverDependantBitmap *Ddb = nullptr;
    // Sprite notification mark: becomes invalid to notify an updated
    // or deleted sprite
    std::shared_ptr<uint32_t> SpriteNotify;
    // Sprite's position
    Point Pos;
    // Texture's offset, *relative* to the logical sprite's position;
    // may be used in case the texture's size is different for any reason
    Point Off;

    ObjTexture() = default;
    ObjTexture(uint32_t sprite_id, Bitmap *bmp, IDriverDependantBitmap *ddb, int x, int y, int xoff = 0, int yoff = 0)
        : SpriteID(sprite_id), Bmp(bmp), Ddb(ddb), Pos(x, y), Off(xoff, yoff) {}
    ObjTexture(ObjTexture &&o) { *this = std::move(o); }
    ~ObjTexture()
    {
        Bmp.reset();
        if (Ddb)
        {
            assert(gfxDriver);
            gfxDriver->DestroyDDB(Ddb);
        }
    }

    // Tests if the sprite change was notified
    inline bool IsChangeNotified() const
    {
        return SpriteNotify && (*SpriteNotify != SpriteID);
    }

    ObjTexture &operator =(ObjTexture &&o)
    {
        SpriteID = o.SpriteID;
        DrawIndex = o.DrawIndex;
        if (Ddb)
        {
            assert(gfxDriver);
            gfxDriver->DestroyDDB(Ddb);
        }
        Bmp = std::move(o.Bmp);
        Ddb = o.Ddb;
        o.Ddb = nullptr;
        Pos = o.Pos;
        Off = o.Off;
        return *this;
    }
};

// ObjectCache stores cached object data, used to determine
// if active sprite / texture should be reconstructed
struct ObjectCache
{
#if (AGS_PLATFORM_DEBUG)
    String tag;
#endif

    std::unique_ptr<Bitmap> image;
    bool  in_use = false; // CHECKME: possibly may be removed
    int   sppic = 0;
    // TODO: pickout tint settings, maybe even share with Char/Obj structs,
    // if plugin API permits!
    short tintr = 0, tintg = 0, tintb = 0, tintamnt = 0, tintlight = 0;
    short lightlev = 0, zoom = 0;
    float rotation = 0.f;
    float pivotx = 0.f, pivoty = 0.f;
    GraphicFlip flip = kFlip_None;
    int   x = 0, y = 0;

    ObjectCache() = default;
    ObjectCache(int pic_, int tintr_, int tintg_, int tintb_, int tint_amnt_, int tint_light_,
                int light_, int zoom_, float rotation_, GraphicFlip flip_, int posx_, int posy_)
        : sppic(pic_), tintr(tintr_), tintg(tintg_), tintb(tintb_)
        , tintamnt(tint_amnt_), tintlight(tint_light_), lightlev(light_)
        , zoom(zoom_), rotation(rotation_), flip(flip_), x(posx_), y(posy_) { }
};

//
// TextureCache class stores textures created by the GraphicsDriver from plain bitmaps.
// Consists of two parts:
// * A long-term MRU cache, which keeps texture data even when it's not in immediate use,
//   and disposes less used textures to free space when reaching the configured mem limit.
// * A short-term cache of texture references, which keeps only weak refs to the textures
//   that are currently in use. This short-term cache lets to keep reusing same texture
//   so long as there's at least one object on screen that uses it.
// NOTE: because of this two-component structure, TextureCache has to override
// number of ResourceCache's parent methods. This design may probably be improved.
class TextureCache :
    public ResourceCache<uint32_t, std::shared_ptr<Texture>>
{
public:
    TextureCache(SpriteCache &spriteset)
        : _spriteset(spriteset) {}
    virtual ~TextureCache() = default;

    // Gets existing texture from either MRU cache, or short-term cache
    const std::shared_ptr<Texture> Get(const uint32_t &sprite_id)
    {
        assert(sprite_id != UINT32_MAX); // only valid sprite IDs may be stored
        if (sprite_id == UINT32_MAX)
            return nullptr;

        // Begin getting texture data, first check the MRU cache
        auto txdata = ResourceCache::Get(sprite_id);
        if (txdata)
            return txdata;

        // If not found in MRU cache, try the short-term cache, which
        // may still hold it so long as there are active textures on screen
        const auto found = _txRefs.find(sprite_id);
        if (found != _txRefs.end())
        {
            txdata = found->second.lock();
            // If found, then cache the texture again, and return
            if (txdata)
            {
                Put(sprite_id, txdata);
                return txdata;
            }
        }
        return nullptr;
    }

    // Gets existing texture, or load a sprite and create texture from it;
    // optionally, if "source" bitmap is provided, then use it
    std::shared_ptr<Texture> GetOrLoad(uint32_t sprite_id, Bitmap *source, bool opaque)
    {
        assert(sprite_id != UINT32_MAX); // only valid sprite IDs may be stored
        if (sprite_id == UINT32_MAX)
            return nullptr;

        // Try getting existing texture first
        auto txdata = Get(sprite_id);
        if (txdata)
            return txdata;

        // If not in any cache, then try loading the sprite's bitmap,
        // and create a texture data from it
        Bitmap *bitmap = source;
        std::unique_ptr<Bitmap> tmp_source;
        if (!source)
        {
            // Following is a logic of not keeping raw sprite in the cache,
            // and thus potentially saving much RAM.
            // - if texture cache's capacity is > 3/4 of raw sprite cache,
            //   then there's little to no practical reason to keep a raw image.
            // This may be adjusted, or added more rules, as seems necessary.
            bool skip_rawcache =
                GetMaxCacheSize() > (3 * (_spriteset.GetMaxCacheSize() / 4));

            if (_spriteset.IsSpriteLoaded(sprite_id) || !skip_rawcache)
            { // if it's already there, or we are not allowed to skip, then cache normally
                bitmap = _spriteset[sprite_id];
            }
            else
            { // if skipping, ask it to only load, but not keep in raw cache
                tmp_source = _spriteset.LoadSpriteNoCache(sprite_id);
                bitmap = tmp_source.get();
            }
            if (!bitmap)
                return nullptr;
        }

        txdata.reset(gfxDriver->CreateTexture(bitmap,
              kTxFlags_Opaque * opaque));
        if (!txdata)
            return nullptr;

        txdata->ID = sprite_id;
        _txRefs[sprite_id] = txdata;
        Put(sprite_id, txdata);
        return txdata;
    }

    // Deletes the cached item
    void Dispose(const uint32_t &sprite_id)
    {
        assert(sprite_id != UINT32_MAX); // only valid sprite IDs may be stored
        // Reset sprite ID for any remaining shared txdata
        DetachSharedTexture(sprite_id);
        ResourceCache::Dispose(sprite_id);
    }

    // Removes the item from the cache and returns to the caller.
    std::shared_ptr<Texture> Remove(const uint32_t &sprite_id)
    {
        assert(sprite_id != UINT32_MAX); // only valid sprite IDs may be stored
        // Reset sprite ID for any remaining shared txdata
        DetachSharedTexture(sprite_id);
        return ResourceCache::Remove(sprite_id);
    }

private:
    size_t CalcSize(const std::shared_ptr<Texture> &item) override
    {
        assert(item);
        return item ? item->GetMemSize() : 0u;
    }

    // Marks a shared texture with the invalid sprite ID,
    // this logically disconnects this texture from the cache,
    // and the game objects will be forced to recreate it on the next update
    void DetachSharedTexture(uint32_t sprite_id)
    {
        const auto found = _txRefs.find(sprite_id);
        if (found != _txRefs.end())
        {
            auto txdata = found->second.lock();
            if (txdata)
                txdata->ID = UINT32_MAX;
            _txRefs.erase(sprite_id);
        }
    }

    // A reference to the raw sprites cache, which is also used to load
    // sprites from the asset file.
    SpriteCache &_spriteset;
    // Texture short-term cache:
    // - caches textures while they are in the immediate use;
    // - this lets to share same texture data among multiple sprites on screen.
    typedef std::weak_ptr<Texture> TexDataRef;
    std::unordered_map<uint32_t, TexDataRef> _txRefs;
} texturecache(spriteset);

// actsps is used for temporary storage of the bitmap and texture
// of the latest version of the sprite (room objects and characters);
// objects sprites begin with index 0, characters are after ACTSP_OBJSOFF
std::vector<ObjTexture> actsps;
// Walk-behind textures (3D renderers only)
std::vector<ObjTexture> walkbehindobj;
// GUI surfaces
std::vector<ObjTexture> guibg;
// Temp GUI surfaces, in case GUI have to be transformed in software drawing mode
std::vector<std::unique_ptr<Bitmap>> guihelpbg;
// GUI render targets, for rendering all controls on same texture buffer
std::vector<IDriverDependantBitmap*> gui_render_tex;
// GUI control surfaces
std::vector<ObjTexture> guiobjbg;
// first control texture index of each GUI
std::vector<int> guiobjddbref;
// Overlays textures
std::vector<ObjTexture> overtxs;
// For debugging room masks
RoomAreaMask debugRoomMask = kRoomAreaNone;
ObjTexture debugRoomMaskObj;
int debugMoveListChar = -1;
ObjTexture debugMoveListObj;
// Mouse cursor texture
ObjTexture cursor_tx;

// Custom Shaders collection
// TODO: RAII wrapper around IGraphicShader and IShaderInstance,
// should dispose using gfxDriver->DeleteShaderProgram etc.
std::vector<IGraphicShader*> customShaders;
std::vector<IShaderInstance*> shaderInstances;

// Draw cache: keep record of all kinds of things related to the previous drawing state
//
// Cached character and object states, used to determine
// whether these require texture update
std::vector<ObjectCache> charcache;
ObjectCache objcache[MAX_ROOM_OBJECTS];
std::vector<Point> overcache;

// Room background sprite
IDriverDependantBitmap* roomBackgroundBmp = nullptr;
// Whether room bg was modified
bool current_background_is_dirty = false;


// Buffer and info flags for viewport/camera pairs rendering;
// Hardware and software modes use different members of this struct
struct RoomCameraDrawData
{
    // TODO: separate camera render target, have 1 per camera, not 1 per view/cam pair
    IDriverDependantBitmap *CamRenderTarget = nullptr;
    IDriverDependantBitmap *ViewRenderTarget = nullptr;
    IDriverDependantBitmap* MaskRenderTarget = nullptr;
    IDriverDependantBitmap* MaskDdb = nullptr;

    // Intermediate bitmap for the software drawing method.
    // We use this bitmap in case room camera has scaling enabled, we draw dirty room rects on it,
    // and then pass to software renderer which draws sprite on top and then either blits or stretch-blits
    // to the virtual screen.
    // For more details see comment in ALSoftwareGraphicsDriver::RenderToBackBuffer().
    PBitmap Buffer;      // this is the actual bitmap
    PBitmap Frame;       // this is either same bitmap reference or sub-bitmap of virtual screen
    bool    IsOffscreen = false; // whether room viewport was offscreen (cannot use sub-bitmap)
    bool    IsOverlap = false; // whether room viewport overlaps any others (marking dirty rects is complicated)

    RoomCameraDrawData() = default;

    RoomCameraDrawData(RoomCameraDrawData&& other) noexcept
    {
        *this = std::move(other);
    }

    RoomCameraDrawData& operator=(RoomCameraDrawData&& other) noexcept
    {
        if (this == &other)
            return *this;

        if (CamRenderTarget)
            gfxDriver->DestroyDDB(CamRenderTarget);
        if (ViewRenderTarget)
            gfxDriver->DestroyDDB(ViewRenderTarget);
        if (MaskRenderTarget)
            gfxDriver->DestroyDDB(MaskRenderTarget);
        if (MaskDdb)
            gfxDriver->DestroyDDB(MaskDdb);

        CamRenderTarget = std::move(other.CamRenderTarget);
        ViewRenderTarget = std::move(other.ViewRenderTarget);
        MaskRenderTarget = std::move(other.MaskRenderTarget);
        MaskDdb = std::move(other.MaskDdb);
        other.CamRenderTarget = nullptr;
        other.ViewRenderTarget = nullptr;
        other.MaskRenderTarget = nullptr;
        other.MaskDdb = nullptr;

        Frame = std::move(other.Frame);
        Buffer = std::move(other.Buffer);
        IsOffscreen = other.IsOffscreen;
        IsOverlap = other.IsOverlap;

        return *this;
    }

    ~RoomCameraDrawData();
};

RoomCameraDrawData::~RoomCameraDrawData()
{
    if (CamRenderTarget)
        gfxDriver->DestroyDDB(CamRenderTarget);
    if (ViewRenderTarget)
        gfxDriver->DestroyDDB(ViewRenderTarget);
    if (MaskRenderTarget)
        gfxDriver->DestroyDDB(MaskRenderTarget);
    if (MaskDdb)
        gfxDriver->DestroyDDB(MaskDdb);
}

std::vector<RoomCameraDrawData> CameraDrawData;


// Describes a texture or node description, for sorting and passing into renderer
struct SpriteListEntry
{
    IDriverDependantBitmap *DDB = nullptr;
    int X = 0;
    int Y = 0;
    int Z = 0;
    Rect AABB;
    // Mark for the render stage callback (if >= 0 other fields are ignored)
    int RenderStage = -1;
    // Optional sprite identifier; used as a second factor when sorting
    uint32_t DrawIndex = 0u;

    SpriteListEntry(IDriverDependantBitmap *ddb, int x, int y, const Rect &aabb)
        : DDB(ddb), X(x), Y(y), Z(0), AABB(aabb), RenderStage(-1), DrawIndex(0u) { }
    SpriteListEntry(IDriverDependantBitmap *ddb, int x, int y, int z, const Rect &aabb, int render_stage, uint32_t draw_index = 0u)
        : DDB(ddb), X(x), Y(y), Z(z), AABB(aabb), RenderStage(render_stage), DrawIndex(draw_index) { }
};

// Two lists of sprites to push into renderer during next render pass
// thingsToDrawList - is the main list, unsorted, drawn in the index order
std::vector<SpriteListEntry> thingsToDrawList;
// sprlist - will be sorted using baseline and appended to main list
std::vector<SpriteListEntry> sprlist;

// For raw drawing
std::unique_ptr<Bitmap> raw_saved_screen;
// Stores cloned surfaces (see DrawingSurface.CreateCopy)
std::unique_ptr<Bitmap> dynamicallyCreatedSurfaces[MAX_DYNAMIC_SURFACES];


void setpal() {
    set_palette_range(palette, 0, 255, 0);
}

Bitmap *CreateCompatBitmap(int width, int height, int col_depth)
{
    return new Bitmap(width, height,
        gfxDriver->GetCompatibleBitmapFormat(col_depth == 0 ? game.GetColorDepth() : col_depth));
}

// PrepareSpriteForUseImpl converts input bitmap to format which may be used
// in AGS sprite operations, including raw drawing operations.
// In addition, in rare cases, it may require a conversion to a format
// compatible with the graphics driver (which may be converted to a texture).
// * conv_to_gamedepth - tells whether the sprite has to be matching game's
//   default color depth; otherwise its color depth is to be kept (if possible).
// * make_opaque - for sprites with alpha channel (ARGB) tells to make their
//   alpha fully opaque, if that's necessary for the sprite's use.
// * keep_mask - tells whether to keep mask pixels when converting from another
//   color depth. May be useful to disable mask when the source is a 8-bit
//   palette-based image and the opaque sprite is intended.
static Bitmap *PrepareSpriteForUseImpl(Bitmap *bitmap, bool conv_to_gamedepth, bool make_opaque, bool keep_mask, const RGB *bm_palette)
{
    // sprite must be converted to game's color depth;
    // this behavior is hardcoded in the current engine version
    const int bmp_col_depth = bitmap->GetColorDepth();
    const int game_col_depth = game.GetColorDepth();

    // Palette must be selected if we convert a 8-bit bitmap for a 32-bit game
    const bool must_switch_palette = conv_to_gamedepth && (bitmap->GetColorDepth() == 8) && (game_col_depth > 8);
    if (must_switch_palette)
        select_palette(bm_palette != nullptr ? bm_palette : palette);

    Bitmap *new_bitmap = bitmap;

    // If it was requested to convert bitmap to the game's default color depth,
    // then do so if bitmap is not matching the game.
    bool was_conv_to_gamedepth = false;
    if (conv_to_gamedepth && (bmp_col_depth != game_col_depth))
    {
        // Prior to downgrading a non-opaque 32-bit sprite,
        // replace its alpha channel to a regular transparency mask.
        if ((bmp_col_depth == 32) && !make_opaque)
        {
            BitmapHelper::ReplaceHalfAlphaWithRGBMask(bitmap);
        }

        new_bitmap = GfxUtil::ConvertBitmap(bitmap, gfxDriver->GetCompatibleBitmapFormat(game_col_depth), keep_mask);
        was_conv_to_gamedepth = true;
    }

    // Handle alpha channel values for 32-bit bitmaps in 32-bit games.
    // If it was requested to make bitmap opaque, then force all alpha to full.
    // If the bitmap was converted from less depth to 32-bit, then create
    // fully-opaque alpha channel, except for the existing MASK_COLOR pixels.
    // Else, 32-bit bitmaps must have transparent pixels marked as MASK_COLOR.
    // This adjustment is currently required for DrawingSurface operations
    // in script. (TODO: find out if this may be removed at some point)
    if ((game_col_depth == 32) && (new_bitmap->GetColorDepth() == 32))
    {
        if (make_opaque)
            BitmapHelper::MakeOpaque(new_bitmap);
        else if (was_conv_to_gamedepth)
            BitmapHelper::MakeOpaqueSkipMask(new_bitmap);
        else
            BitmapHelper::ReplaceZeroAlphaWithRGBMask(new_bitmap);
    }
    
    // Finally, if we did not create a new copy already, - ensure gfxdriver compatible format
    if (new_bitmap == bitmap)
        new_bitmap = GfxUtil::ConvertBitmap(bitmap, gfxDriver->GetCompatibleBitmapFormat(bitmap->GetColorDepth()), keep_mask);

    if (must_switch_palette)
        unselect_palette();

    return new_bitmap;
}

Bitmap *PrepareSpriteForUse(Bitmap* bitmap, bool conv_to_gamedepth, bool make_opaque, bool keep_mask, const RGB *bm_palette)
{
    Bitmap *new_bitmap = PrepareSpriteForUseImpl(bitmap, conv_to_gamedepth, make_opaque, keep_mask, bm_palette);
    if (new_bitmap != bitmap)
        delete bitmap;
    return new_bitmap;
}

PBitmap PrepareSpriteForUse(PBitmap bitmap, bool conv_to_gamedepth, bool make_opaque, bool keep_mask, const RGB *bm_palette)
{
    Bitmap *new_bitmap = PrepareSpriteForUseImpl(bitmap.get(), conv_to_gamedepth, make_opaque, keep_mask, bm_palette);
    return new_bitmap == bitmap.get() ? bitmap : PBitmap(new_bitmap); // if bitmap is same, don't create new smart ptr!
}

Bitmap *CopyScreenIntoBitmap(int width, int height, const Rect *src_rect,
    bool at_native_res, uint32_t batch_skip_filter)
{
    Bitmap *dst = new Bitmap(width, height, game.GetColorDepth());
    GraphicResolution want_fmt;
    // If the size and color depth are supported, then we may copy right into our final bitmap
    if (gfxDriver->GetCopyOfScreenIntoBitmap(dst, src_rect, at_native_res, &want_fmt, batch_skip_filter))
        return dst;

    // Otherwise we might need to copy between few bitmaps...
    // Get screenshot in the suitable format
    std::unique_ptr<Bitmap> buf_screenfmt(new Bitmap(want_fmt.Width, want_fmt.Height, want_fmt.ColorDepth));
    gfxDriver->GetCopyOfScreenIntoBitmap(buf_screenfmt.get(), src_rect, at_native_res, nullptr, batch_skip_filter);
    // If color depth does not match, and we must stretch-blit, then we need another helper bmp,
    // because Allegro does not support stretching with mismatching color depths
    std::unique_ptr<Bitmap> buf_fixdepth;
    Bitmap *blit_from = buf_screenfmt.get();
    if ((dst->GetSize() != blit_from->GetSize())
        && (want_fmt.ColorDepth != game.GetColorDepth()))
    {
        buf_fixdepth.reset(new Bitmap(want_fmt.Width, want_fmt.Height, game.GetColorDepth()));
        buf_fixdepth->Blit(buf_screenfmt.get());
        blit_from = buf_fixdepth.get();
    }

    // Now either blit or stretch-blit
    if (dst->GetSize() == blit_from->GetSize())
    {
        dst->Blit(blit_from);
    }
    else
    {
        dst->StretchBlt(blit_from, RectWH(dst->GetSize()));
    }
    return dst;
}

void create_blank_image(int coldepth)
{
    std::unique_ptr<Bitmap> blank(CreateCompatBitmap(16, 16, coldepth));
    blank->Clear();
    blankImage = gfxDriver->CreateDDBFromBitmap(blank.get(), kTxFlags_Opaque);
    blankSidebarImage = gfxDriver->CreateDDBFromBitmap(blank.get(), kTxFlags_Opaque);
}

void destroy_blank_image()
{
    if (blankImage)
        gfxDriver->DestroyDDB(blankImage);
    if (blankSidebarImage)
        gfxDriver->DestroyDDB(blankSidebarImage);
    blankImage = nullptr;
    blankSidebarImage = nullptr;
}

int MakeColor(int color_index)
{
    return BitmapHelper::AGSColorToBitmapColor(color_index, game.GetColorDepth());
}

void init_draw_method()
{
    dispose_draw_method(); // ensure that previous draw resources are disposed

    drawstate.SoftwareRender = !gfxDriver->HasAcceleratedTransform();
    drawstate.FullFrameRedraw = gfxDriver->RequiresFullRedrawEachFrame();
    GUI::Context.SoftwareRender = drawstate.SoftwareRender;

    // Must init this as early as possible, as this affects bitmap->texture conv
    gfxDriver->UseSmoothScaling(play.ShouldAASprites());

    if (drawstate.SoftwareRender)
    {
        drawstate.WalkBehindMethod = DrawOverCharSprite;
    }
    else
    {
        drawstate.WalkBehindMethod = DrawAsSeparateSprite;
        create_blank_image(game.GetColorDepth());
        size_t tx_cache_size = usetup.TextureCacheSize * 1024;
        // If graphics driver can report available texture memory,
        // then limit the setting by, let's say, 66% of it (we use it for other things)
        uint64_t avail_tx_mem = gfxDriver->GetAvailableTextureMemory();
        if (avail_tx_mem > 0)
            tx_cache_size = std::min<size_t>(SIZE_MAX, std::min<uint64_t>(tx_cache_size, avail_tx_mem * 0.66));
        texturecache.SetMaxCacheSize(tx_cache_size);
        Debug::Printf("Texture cache set: %zu KB", tx_cache_size / 1024);
    }

    on_mainviewport_changed();
    init_room_drawdata();
    if (gfxDriver->UsesMemoryBackBuffer())
        gfxDriver->GetMemoryBackBuffer()->Clear();

    // Allocate a single shader and shader instance slot for default "null" shader
    add_custom_shader(nullptr, 0u);
    add_shader_instance(nullptr, 0u);
}

void dispose_draw_method()
{
    dispose_room_drawdata();
    dispose_invalid_regions(false);
    destroy_blank_image();
    dispose_all_custom_shaders();
}

static void alloc_fixed_drawindexes()
{
    uint32_t draw_index = 1u; // DrawIndex 0 is reserved for walk-behinds
    for (auto &actsp : actsps)
        actsp.DrawIndex = draw_index++;
    for (auto &guidraw : guibg)
        guidraw.DrawIndex = draw_index++;
    drawstate.FixedDrawIndexBase = draw_index;
    drawstate.NextDrawIndex = draw_index;
}

void init_game_drawdata()
{
    // character and object caches
    charcache.resize(game.numcharacters);
    for (size_t i = 0; i < (size_t)MAX_ROOM_OBJECTS; ++i)
        objcache[i] = ObjectCache();
#if (AGS_PLATFORM_DEBUG)
    for (auto &ch : game.chars)
        charcache[ch.index_id].tag.Format("CHAR%d:%s", ch.index_id, ch.scrname.GetCStr());
#endif

    size_t actsps_num = game.numcharacters + MAX_ROOM_OBJECTS;
    actsps.resize(actsps_num);
    
    guihelpbg.resize(game.numgui);
    guibg.resize(game.numgui);
    gui_render_tex.resize(game.numgui);
    int guio_num = 0;
    // Prepare GUI cache lists and build the quick reference for controls cache
    guiobjddbref.resize(game.numgui);
    for (const auto &gui : guis)
    {
        guiobjddbref[gui.GetID()] = guio_num;
        guio_num += gui.GetControlCount();
    }
    guiobjbg.resize(guio_num);
    alloc_fixed_drawindexes();
}

extern void dispose_engine_overlay();

void dispose_game_drawdata()
{
    clear_drawobj_cache(false /* reset everything */);

    charcache.clear();
    actsps.clear();
    walkbehindobj.clear();
    guihelpbg.clear();
    texturecache_clear();
    guibg.clear();
    gui_render_tex.clear();
    guiobjbg.clear();
    guiobjddbref.clear();

    dispose_engine_overlay();
}

static void dispose_debug_room_drawdata()
{
    debugRoomMaskObj = ObjTexture();
    debugMoveListObj = ObjTexture();
}

void dispose_room_drawdata()
{
    CameraDrawData.clear();
    dispose_invalid_regions(true);
}

void clear_drawobj_cache(bool keep_sprite_callbacks)
{
    // clear the character cache
    for (auto &cc : charcache)
    {
        cc = ObjectCache();
    }
    // clear the object cache
    for (int i = 0; i < MAX_ROOM_OBJECTS; ++i)
    {
        objcache[i] = ObjectCache();
    }
    // room overlays cache
    overcache.clear();

    // cleanup Character + Room object textures
    for (auto &o : actsps) o = ObjTexture();
    for (auto &o : walkbehindobj) o = ObjTexture();
    // cleanup GUI and controls textures
    for (auto &o : guibg) o = ObjTexture();
    for (auto &tex : gui_render_tex)
    {
        if (tex)
            gfxDriver->DestroyDDB(tex);
        tex = nullptr;
    }
    for (auto &o : guiobjbg) o = ObjTexture();
    for (auto &hbg : guihelpbg) hbg.reset();
    overtxs.clear();
    // Mouse cursor texture
    cursor_tx = ObjTexture();

    // Clear sprite update notification blocks
    if (keep_sprite_callbacks)
    {
        std::unordered_map<sprkey_t, SpriteNotifyControl> clean_map;
        for (const auto &n : drawstate.SpriteNotifyMap)
        {
            if (n.second.SpriteUpdated)
                clean_map.insert(n);
        }
        drawstate.SpriteNotifyMap = std::move(clean_map);
    }
    else
    {
        drawstate.SpriteNotifyMap.clear();
    }

    dispose_debug_room_drawdata();
}

void release_drawobj_rendertargets()
{
    if (!gfxDriver->ShouldReleaseRenderTargets())
        return;

    gfxDriver->ClearDrawLists(); // force clear to ensure nothing stays cached
    for (auto &camdata : CameraDrawData)
    {
        if (camdata.CamRenderTarget)
            gfxDriver->DestroyDDB(camdata.CamRenderTarget);
        camdata.CamRenderTarget = nullptr;
        if (camdata.ViewRenderTarget)
            gfxDriver->DestroyDDB(camdata.ViewRenderTarget);
        camdata.ViewRenderTarget = nullptr;
        if (camdata.MaskRenderTarget)
            gfxDriver->DestroyDDB(camdata.MaskRenderTarget);
        camdata.MaskRenderTarget = nullptr;
    }
    for (auto &tex : gui_render_tex)
    {
        if (tex)
            gfxDriver->DestroyDDB(tex);
        tex = nullptr;
    }
}

void on_mainviewport_changed()
{
    if (!drawstate.FullFrameRedraw)
    {
        const auto &view = play.GetMainViewport();
        set_invalidrects_globaloffs(view.Left, view.Top);
        // the black background region covers whole game screen
        init_invalid_regions(-1, game.GetGameRes(), RectWH(game.GetGameRes()));
        if (game.GetGameRes().ExceedsByAny(view.GetSize()))
            clear_letterbox_borders();
    }
}

// Allocates a bitmap for rendering camera/viewport pair (software render mode)
void prepare_roomview_frame(Viewport *view)
{
    if (!view->GetCamera()) return; // no camera link
    const int view_index = view->GetID();
    const Size view_sz = view->GetRect().GetSize();
    const Size cam_sz = view->GetCamera()->GetRect().GetSize();
    const bool has_rotation = view->GetCamera()->GetRotation() != 0.f;
    RoomCameraDrawData &draw_dat = CameraDrawData[view_index];
    // We use intermediate bitmap to render camera/viewport pair in software mode under these conditions:
    // * camera size and viewport size are different (this may be suboptimal to paint dirty rects stretched,
    //   and also Allegro backend cannot stretch background of different colour depth).
    // * viewport is located outside of the virtual screen (even if partially): subbitmaps cannot contain
    //   regions outside of master bitmap, and we must not clamp surface size to virtual screen because
    //   plugins may want to also use viewport bitmap, therefore it should retain full size.
    // * a mask sprite is assigned to the viewport.
    if (cam_sz == view_sz && !draw_dat.IsOffscreen && !has_rotation &&
        view->GetMaskSprite() == 0)
    { // note we keep the buffer allocated in case it will become useful later
        draw_dat.Frame.reset();
    }
    else
    {
        PBitmap &camera_frame = draw_dat.Frame;
        PBitmap &camera_buffer = draw_dat.Buffer;
        if (!camera_buffer || camera_buffer->GetWidth() < cam_sz.Width || camera_buffer->GetHeight() < cam_sz.Height)
        {
            // Allocate new buffer bitmap with an extra size in case they will want to zoom out
            // Limit each dimension before doubling to avoid integer overflow
            const Size alloc_sz(
                std::max(cam_sz.Width, std::min(cam_sz.Width, INT32_MAX / 2) * 2),
                std::max(cam_sz.Height, std::min(cam_sz.Height, INT32_MAX / 2) * 2));
            camera_buffer.reset(new Bitmap(alloc_sz.Width, alloc_sz.Height, gfxDriver->GetMemoryBackBuffer()->GetColorDepth()));
        }

        if (!camera_frame || camera_frame->GetSize() != cam_sz)
        {
            camera_frame.reset(BitmapHelper::CreateSubBitmap(camera_buffer.get(), RectWH(cam_sz)));
        }
    }
}

// Syncs room viewport and camera in case either size has changed
void sync_roomview(Viewport *view)
{
    if (view->GetCamera() == nullptr)
        return;
    // Note the dirty regions' viewport is found using absolute offset on game screen
    init_invalid_regions(view->GetID(),
        view->GetCamera()->GetRect().GetSize(),
        play.GetRoomViewportAbs(view->GetID()));
    prepare_roomview_frame(view);
}

void init_room_drawdata()
{
    if (displayed_room < 0)
        return; // not loaded yet

    // Must realloc, because the ObjTextures are cleared on room change
    alloc_fixed_drawindexes();

    if (drawstate.WalkBehindMethod == DrawAsSeparateSprite)
    {
        walkbehinds_generate_sprites();
    }

    // Update debug overlays, if any were on
    debug_draw_room_mask(debugRoomMask);
    debug_draw_movelist(debugMoveListChar);

    const int view_count = play.GetRoomViewportCount();
    CameraDrawData.resize(view_count);
    if (!drawstate.FullFrameRedraw)
    {
        // Make sure camera frame buffers are created for software drawing
        for (int i = 0; i < view_count; ++i)
            sync_roomview(play.GetRoomViewport(i).get());

#if (AGS_PLATFORM_DEBUG)
    for (size_t i = 0; i < (size_t)thisroom.Objects.size(); ++i)
        objcache[i].tag.Format("OBJ%d:%s", (int)i, thisroom.Objects[i].ScriptName.GetCStr());
#endif
    }
}

void on_roomviewport_created(int index)
{
    if (displayed_room < 0)
        return;
    if ((size_t)index < CameraDrawData.size())
        return;
    CameraDrawData.resize(index + 1);
}

void on_roomviewport_deleted(int index)
{
    if (displayed_room < 0)
        return;
    CameraDrawData.erase(CameraDrawData.begin() + index);
    if (!drawstate.FullFrameRedraw)
        delete_invalid_regions(index);
}

void on_roomviewport_changed(Viewport *view)
{
    // Following update is only interesting for the software renderer
    if (drawstate.FullFrameRedraw || (displayed_room < 0))
        return;
    if (!view->IsVisible() || view->GetCamera() == nullptr)
        return;
    CameraDrawData[view->GetID()].IsOffscreen =
        !IsRectInsideRect(RectWH(gfxDriver->GetMemoryBackBuffer()->GetSize()), view->GetRect());
    // Always resync, because dirty rects store viewport's screen position too:
    // if left stale, they will blit the room onto the old position when drawing
    // directly to the screen, and may write past the backbuffer's bounds.
    sync_roomview(view);
    // TODO: don't have to do this all the time, perhaps do "dirty rect" method
    // and only clear previous viewport location?
    invalidate_screen();
    gfxDriver->GetMemoryBackBuffer()->Clear();
}

void detect_roomviewport_overlaps(size_t z_index)
{
    // Following update is only interesting for the software renderer
    if (drawstate.FullFrameRedraw || (displayed_room < 0))
        return;
    // Find out if we overlap or are overlapped by anything;
    const auto &viewports = play.GetRoomViewportsZOrdered();
    for (; z_index < viewports.size(); ++z_index)
    {
        auto this_view = viewports[z_index];
        const int this_id = this_view->GetID();
        bool is_overlap = false;
        if (!this_view->IsVisible()) continue;
        for (size_t z_index2 = 0; z_index2 < z_index; ++z_index2)
        {
            if (!viewports[z_index2]->IsVisible()) continue;
            if (AreRectsIntersecting(this_view->GetRect(), viewports[z_index2]->GetRect()))
            {
                is_overlap = true;
                break;
            }
        }
        if (CameraDrawData[this_id].IsOverlap != is_overlap)
        {
            CameraDrawData[this_id].IsOverlap = is_overlap;
            prepare_roomview_frame(this_view.get());
        }
    }
}

void on_roomcamera_changed(Camera *cam)
{
    // Following update is only interesting for the software renderer
    if (drawstate.FullFrameRedraw || (displayed_room < 0))
        return;
    if (cam->HasChangedSize())
    {
        auto viewrefs = cam->GetLinkedViewports();
        for (auto vr : viewrefs)
        {
            PViewport vp = vr.lock();
            if (vp)
                sync_roomview(vp.get());
        }
    }
    // TODO: only invalidate what this particular camera sees
    invalidate_screen();
}

void mark_object_changed(int objid)
{
    objcache[objid].y = -9999;
}

void reset_drawobj_dynamic_index()
{
    drawstate.NextDrawIndex = drawstate.FixedDrawIndexBase;
}

void add_drawobj_for_overlay(int objnum)
{
    if (objnum > 0)
    {
        if (static_cast<uint32_t>(objnum) >= overtxs.size())
        {
            overtxs.resize(static_cast<uint32_t>(objnum) + 1);
            if (drawstate.SoftwareRender)
                overcache.resize(static_cast<uint32_t>(objnum) + 1, Point(INT32_MIN, INT32_MIN));
        }

        overtxs[objnum].DrawIndex = drawstate.NextDrawIndex;
        drawstate.NextDrawIndex = (drawstate.NextDrawIndex == UINT32_MAX) ? drawstate.FixedDrawIndexBase : drawstate.NextDrawIndex + 1;
    }
}

void reset_drawobj_for_overlay(int objnum)
{
    if (objnum > 0 && static_cast<size_t>(objnum) < overtxs.size())
    {
        overtxs[objnum] = ObjTexture();
        if (drawstate.SoftwareRender)
            overcache[objnum] = Point(INT32_MIN, INT32_MIN);
    }
}

uint32_t add_sprite_changed_callback(int sprnum, ISpriteUser *user)
{
    // don't register this callback if sprite does not exist, or if it's not dynamic
    if (!spriteset.DoesSpriteExist(sprnum) || !game.SpriteInfos[sprnum].IsDynamicSprite())
        return 0u;

    SpriteNotifyControl *notify_ctrl;
    auto it_notify = drawstate.SpriteNotifyMap.find(sprnum);
    if (it_notify != drawstate.SpriteNotifyMap.end())
        notify_ctrl = &it_notify->second;
    else
        notify_ctrl = &drawstate.SpriteNotifyMap.insert(std::make_pair(sprnum, sprnum)).first->second;
    return notify_ctrl->SpriteUpdated.Add(user, &ISpriteUser::OnSpriteUpdate);
}

void remove_sprite_changed_callback(int sprnum, ISpriteUser *user)
{
    // don't register this callback if sprite does not exist, or if it's not dynamic
    if (!spriteset.DoesSpriteExist(sprnum) || !game.SpriteInfos[sprnum].IsDynamicSprite())
        return;

    auto it_notify = drawstate.SpriteNotifyMap.find(sprnum);
    if (it_notify != drawstate.SpriteNotifyMap.end())
    {
        it_notify->second.SpriteUpdated.Remove(user);
    }
}

void replace_sprite_changed_callback(int old_sprnum, int new_sprnum, ISpriteUser *user)
{
    // NOTE: keep in mind that, because of how dynamic sprites are referenced in script,
    // new dynamic sprites may accidentally get same IDs as previously deleted ones,
    // so we cannot tell that if sprite numbers are equal then it's the same sprite.
    if ((old_sprnum != new_sprnum) && (old_sprnum > 0))
    {
        remove_sprite_changed_callback(old_sprnum, user);
    }

    // NOTE: add_sprite_changed_callback will not add the same callback twice, so it's safe to call always
    if ((new_sprnum > 0) && spriteset.DoesSpriteExist(new_sprnum) && game.SpriteInfos[new_sprnum].IsDynamicSprite())
    {
        add_sprite_changed_callback(new_sprnum, user);
    }
}

void notify_sprite_changed(int sprnum, bool deleted)
{
    assert(sprnum >= 0 && static_cast<uint32_t>(sprnum) < game.SpriteInfos.size());
    // Update texture cache (regen texture or clear from cache)
    if (deleted)
        clear_shared_texture(sprnum);
    else
        update_shared_texture(sprnum);

    // For texture-based renderers updating a shared texture will already
    // update all the related drawn objects on screen. But there are still
    // few cases where that won't be enough:
    // 1. Software renderer, currently does not use shared texture objects,
    // so won't be able to detect that anything have changed.
    // (This maybe can be resolved, syncing how software mode DDBs work with
    // real texture-based ones)
    // 2. There are still objects, such as GUIs and GUI controls, which
    // do not pass sprites directly to the renderer, but blit them onto the
    // intermediate images first. For these we need a direct notification
    // mechanism, via callbacks, that would let them mark themselves as
    // modified. E.g. inventory windows would need to be redrawn whenever
    // a dynamic sprite assigned as a inventory item's graphic was edited.
    // 3. Following notification mechanism also makes it simpler to
    // notify texture-based renderers in a specific case when a deleted
    // sprite was replaced by another of same ID.
    {
        auto it_notify = drawstate.SpriteNotifyMap.find(sprnum);
        if (it_notify != drawstate.SpriteNotifyMap.end())
        {
            if (it_notify->second.NotifyMark)
                *it_notify->second.NotifyMark = UINT32_MAX; // set notification mark
            it_notify->second.NotifyMark.reset(); // detach the notification mark
            it_notify->second.SpriteUpdated(sprnum); // run callback

            // NOTE: only erase the notification object here if there are no registered
            // callbacks left. Unfortunately, the mechanics of dynamic sprites in the
            // engine are such that if a old sprite got deleted and a new one created
            // immediately after, then there's a chance that it will get same ID.
            // Many games have a oversight where they do not reassign a new sprite
            // to an object, but it gets "hooked up" having accidentally same ID.
            if (deleted && !it_notify->second.SpriteUpdated)
                drawstate.SpriteNotifyMap.erase(it_notify); // remove the control entry
        }
    }
}

void texturecache_get_state(size_t &max_size, size_t &cur_size, size_t &locked_size, size_t &ext_size)
{
    max_size = texturecache.GetMaxCacheSize();
    cur_size = texturecache.GetCacheSize();
    locked_size = texturecache.GetLockedSize();
    ext_size = texturecache.GetExternalSize();
}

size_t texturecache_get_size()
{
    return texturecache.GetCacheSize();
}

void texturecache_clear()
{
    texturecache.Clear();
}

void update_shared_texture(uint32_t sprite_id)
{
    auto txdata = texturecache.Get(sprite_id);
    if (!txdata)
        return;

    const auto &res = txdata->Res;
    if (res.Width == game.SpriteInfos[sprite_id].Width &&
        res.Height == game.SpriteInfos[sprite_id].Height)
    {
        gfxDriver->UpdateTexture(txdata.get(), spriteset[sprite_id], false);
    }
    else
    {
        // Remove texture from cache, assume it will be recreated on demand
        texturecache.Dispose(sprite_id);
    }
}

void clear_shared_texture(uint32_t sprite_id)
{
    texturecache.Dispose(sprite_id);
}

std::shared_ptr<Texture> texturecache_precache(uint32_t sprite_id)
{
    return texturecache.GetOrLoad(sprite_id, nullptr, false);
}

void add_custom_shader(IGraphicShader *shader, uint32_t at_index)
{
    if (customShaders.size() <= at_index)
    {
        customShaders.resize(at_index + 1);
    }
    else if (customShaders[at_index] != nullptr)
    {
        delete_custom_shader(at_index);
    }

    customShaders[at_index] = shader;
}

IGraphicShader *get_custom_shader(uint32_t sh_index)
{
    if (sh_index >= customShaders.size())
        return nullptr;
    return customShaders[sh_index];
}

void delete_custom_shader(uint32_t shader_id)
{
    if (shader_id < customShaders.size() && customShaders[shader_id] != nullptr)
    {
        gfxDriver->DeleteShaderProgram(customShaders[shader_id]);
        customShaders[shader_id] = {};
    }
}

void add_shader_instance(Engine::IShaderInstance *shader_instance, uint32_t at_index)
{
    if (shaderInstances.size() <= at_index)
    {
        shaderInstances.resize(at_index + 1);
    }
    else if (shaderInstances[at_index] != nullptr)
    {
        delete_shader_instance(at_index);
    }

    shaderInstances[at_index] = shader_instance;
}

IShaderInstance *get_shader_instance(uint32_t shinst_index)
{
    if (shinst_index >= shaderInstances.size())
        return nullptr;
    return shaderInstances[shinst_index];
}

void delete_shader_instance(uint32_t shader_inst_id)
{
    if (shader_inst_id < shaderInstances.size() && shaderInstances[shader_inst_id] != nullptr)
    {
        gfxDriver->DeleteShaderInstance(shaderInstances[shader_inst_id]);
        shaderInstances[shader_inst_id] = {};
    }
}

void dispose_all_custom_shaders()
{
    for (auto &shinst : shaderInstances)
    {
        if (shinst)
            gfxDriver->DeleteShaderInstance(shinst);
    }
    shaderInstances.clear();
    for (auto &sh : customShaders)
    {
        if (sh)
            gfxDriver->DeleteShaderProgram(sh);
    }
    customShaders.clear();
}

static void update_global_shader_constants()
{
    GlobalShaderConstants constants;
    auto now = Clock::now();
    // TODO: perhaps count time since engine launched?
    auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
    constants.Time = static_cast<float>(now_ms) / 1000.f;
    constants.GameFrame = get_loop_counter();
    gfxDriver->SetGlobalShaderConstants(constants);
}

Bitmap *initialize_sprite(sprkey_t index, Bitmap *image, uint32_t &sprite_flags)
{
    return PrepareSpriteForUse(image, (sprite_flags & SPF_KEEPDEPTH) == 0);
}

void post_init_sprite(sprkey_t index)
{
    pl_run_plugin_hooks(kPluginEvt_SpriteLoad, index);
}

void invalidate_screen()
{
    invalidate_all_rects();
}

void invalidate_camera_frame(int index)
{
    invalidate_all_camera_rects(index);
}

void invalidate_rect(int x1, int y1, int x2, int y2, bool in_room)
{
    invalidate_rect_ds(x1, y1, x2, y2, in_room);
}

void invalidate_sprite(int x1, int y1, IDriverDependantBitmap *pic, bool in_room)
{
    invalidate_rect_ds(x1, y1, x1 + pic->GetWidth(), y1 + pic->GetHeight(), in_room);
}

void invalidate_sprite_glob(int x1, int y1, IDriverDependantBitmap *pic)
{
    invalidate_rect_global(x1, y1, x1 + pic->GetWidth(), y1 + pic->GetHeight());
}

void mark_current_background_dirty()
{
    current_background_is_dirty = true;
}


void draw_and_invalidate_text(Bitmap *ds, int x1, int y1, int font, color_t text_color, const char *text)
{
    wouttext_outline(ds, x1, y1, font, text_color, text);
    invalidate_rect(x1, y1, x1 + get_text_width_outlined(text, font),
        y1 + get_font_height_outlined(font) + 1, false);
}

// Renders black borders for the legacy boxed game mode,
// where whole game screen changes size between large and small rooms
static void render_black_borders()
{
    const Rect &viewport = play.GetMainViewport();
    if (viewport.Top > 0)
    {
        // letterbox borders
        blankImage->SetStretch(game.GetGameRes().Width, viewport.Top, false);
        gfxDriver->DrawSprite(0, 0, blankImage);
        gfxDriver->DrawSprite(0, viewport.Bottom + 1, blankImage);
    }
    if (viewport.Left > 0)
    {
        // sidebar borders for widescreen
        blankSidebarImage->SetStretch(viewport.Left, viewport.GetHeight(), false);
        gfxDriver->DrawSprite(0, 0, blankSidebarImage);
        gfxDriver->DrawSprite(viewport.Right + 1, 0, blankSidebarImage);
    }
}


extern volatile bool game_update_suspend;
extern volatile bool want_exit, abort_engine;

void render_to_screen()
{
    // Stage: final plugin callback (still drawn on game screen)
    if (pl_any_want_hook(kPluginEvt_FinalScreenDraw))
    {
        gfxDriver->BeginSpriteBatch(play.GetMainViewport(),
            play.GetGlobalTransform(drawstate.FullFrameRedraw), (GraphicFlip)play.screen_flipped);
        gfxDriver->AddRenderEvent(kPluginEvt_FinalScreenDraw, 0);
        gfxDriver->EndSpriteBatch();
    }
    // Stage: engine overlay
    construct_engine_overlay();

    // Try set new vsync value, and remember the actual result
    if (isTimerFpsMaxed())
    {
        gfxDriver->SetVsync(false);
    }
    else
    {
        bool new_vsync = gfxDriver->SetVsync(scsystem.vsync > 0);
        if (new_vsync != (scsystem.vsync != 0))
            System_SetVSyncInternal(new_vsync);
    }

    // Set global constants for any shaders to use
    update_global_shader_constants();

    bool succeeded = false;
    while (!succeeded && !want_exit && !abort_engine)
    {
        try
        {
            if (drawstate.FullFrameRedraw)
            {
                gfxDriver->Render();
            }
            else
            {
                // NOTE: the shake yoff and global flip here will only be used by a software renderer;
                // as hw renderers have these as transform parameters for the parent scene nodes.
                // This may be a matter for the future code improvement.
                //
                // For software renderer, need to blacken upper part of the game frame when shaking screen moves image down
                if (play.shake_screen_yoff > 0)
                {
                    const Rect &viewport = play.GetMainViewport();
                    gfxDriver->ClearRectangle(viewport.Left, viewport.Top, viewport.GetWidth() - 1, play.shake_screen_yoff, nullptr);
                }
                gfxDriver->Render(0, play.shake_screen_yoff, (GraphicFlip)play.screen_flipped);
            }
            succeeded = true;
        }
        catch (Ali3DFullscreenLostException& e) 
        {
            Debug::Printf("Renderer exception: %s", e.Message.GetCStr());
            do
            {
                sys_evt_process_pending();
                platform->Delay(300);
            } while (game_update_suspend && (!want_exit) && (!abort_engine));
        }
    }
}

// Blanks out borders around main viewport in case it became smaller (e.g. after loading another room)
void clear_letterbox_borders()
{
    const Rect &viewport = play.GetMainViewport();
    gfxDriver->ClearRectangle(0, 0, game.GetGameRes().Width - 1, viewport.Top - 1, nullptr);
    gfxDriver->ClearRectangle(0, viewport.Bottom + 1, game.GetGameRes().Width - 1, game.GetGameRes().Height - 1, nullptr);
}

void draw_sprite_support_alpha(Bitmap *ds, int xpos, int ypos, Bitmap *image,
                               BlendMode blend_mode, int alpha)
{
    if (alpha <= 0)
        return;

    GfxUtil::DrawSpriteBlend(ds, Point(xpos, ypos), image, blend_mode, alpha);
}

void draw_sprite_slot_support_alpha(Bitmap *ds, int xpos, int ypos, int src_slot,
                                    BlendMode blend_mode, int alpha)
{
    draw_sprite_support_alpha(ds, xpos, ypos, spriteset[src_slot], blend_mode, alpha);
}

IDriverDependantBitmap* recycle_ddb_bitmap(IDriverDependantBitmap *ddb,
    Common::Bitmap *source, bool opaque)
{
    const int txflags = opaque * kTxFlags_Opaque;

    assert(source);
    if (ddb && // already has an allocated DDB,
        (drawstate.SoftwareRender || // is software renderer, or...
        ((ddb->GetRefID() == UINT32_MAX) && // the texture is *not identified*, and...
            (ddb->MatchesFormat(source))))) // existing DDB format matches
        gfxDriver->UpdateDDBFromBitmap(ddb, source);
    else if (ddb) // if existing texture format does not match, then create a new texture
        ddb->AttachData(std::shared_ptr<Texture>(gfxDriver->CreateTexture(source, txflags)), txflags);
    else // ...else allocated new DDB
        ddb = gfxDriver->CreateDDBFromBitmap(source, txflags);
    return ddb;
}

IDriverDependantBitmap* recycle_ddb_sprite(IDriverDependantBitmap *ddb, uint32_t sprite_id,
    Common::Bitmap *source, bool opaque)
{
    // If sprite_id is not cachable, then fallback to a simpler variant
    if (drawstate.SoftwareRender || sprite_id == UINT32_MAX)
    {
        if (!source && (sprite_id < UINT32_MAX))
            source = spriteset[sprite_id];
        return recycle_ddb_bitmap(ddb, source, opaque);
    }

    if (ddb && ddb->IsValid() && ddb->GetRefID() == sprite_id)
        return ddb; // texture in sync

    auto txdata = texturecache.GetOrLoad(sprite_id, source, opaque);
    if (!txdata)
    {
        // On failure - invalidate ddb (we don't want to draw old pixels);
        // or create a dummy one in case it did not exist
        if (ddb)
            ddb->DetachData();
        else
            ddb = gfxDriver->CreateDDB();
        return ddb;
    }

    const int txflags = kTxFlags_Opaque * opaque;
    if (ddb)
        ddb->AttachData(txdata, txflags);
    else
        ddb = gfxDriver->CreateDDB(txdata, txflags);
    return ddb;
}

IDriverDependantBitmap* recycle_render_target(IDriverDependantBitmap *ddb, int width, int height, int col_depth, bool opaque)
{
    if (ddb && (ddb->GetWidth() == width) && (ddb->GetHeight() == height))
        return ddb;
    if (ddb)
        gfxDriver->DestroyDDB(ddb);
    return gfxDriver->CreateRenderTargetDDB(width, height, col_depth, opaque ? kTxFlags_Opaque : kTxFlags_None);
}

// FIXME: make opaque a property of ObjTexture?!
static void sync_object_texture(ObjTexture &obj, bool opaque = false)
{
    obj.Ddb = recycle_ddb_sprite(obj.Ddb, obj.SpriteID, obj.Bmp.get(), opaque);

    // Handle notification control block for the dynamic sprites
    if ((obj.SpriteID != UINT32_MAX) && game.SpriteInfos[obj.SpriteID].IsDynamicSprite())
    {
        // For dynamic sprite: check and update a notification block for this drawable
        if (!obj.SpriteNotify || (*obj.SpriteNotify != obj.SpriteID))
        {
            auto it_notify = drawstate.SpriteNotifyMap.find(obj.SpriteID);
            if (it_notify == drawstate.SpriteNotifyMap.end())
            { // if control entry does not exist, then create and share one
                obj.SpriteNotify = std::make_shared<uint32_t>(obj.SpriteID);
                drawstate.SpriteNotifyMap.insert(std::make_pair(obj.SpriteID, obj.SpriteNotify));
            }
            else if (!it_notify->second.NotifyMark)
            { // if control entry exists, but mark is not allocated, then create one
                it_notify->second.NotifyMark = std::make_shared<uint32_t>(obj.SpriteID);
                obj.SpriteNotify = it_notify->second.NotifyMark;
            }
            else
            { // if control entry exists and mark allocated, then use one
                obj.SpriteNotify = it_notify->second.NotifyMark;
            }
        }
    }
    else
    {
        obj.SpriteNotify = nullptr; // reset, for static sprite or without ID
    }
}

//------------------------------------------------------------------------
// Functions for filling the lists of sprites to render
static void clear_draw_list()
{
    thingsToDrawList.clear();
}

static void add_thing_to_draw(IDriverDependantBitmap* ddb, int x, int y)
{
    assert(ddb);
    thingsToDrawList.push_back(SpriteListEntry(ddb, x, y, RectWH(x, y, ddb->GetWidth(), ddb->GetHeight())));
}

static void add_render_stage(int stage)
{
    thingsToDrawList.push_back(SpriteListEntry(nullptr, 0, 0, 0, Rect(), stage));
}

static void clear_sprite_list()
{
    sprlist.clear();
}

// Adds DDB to the sprlist, accepts origin's position x,y (sprite's alignment
// may be found by reading DDB's GetOrigin()), and final AABB in absolute coordinates
// (latter is required for the software renderer).
static void add_to_sprite_list(IDriverDependantBitmap* ddb, int x, int y,
    const Rect &aabb, int zorder, uint32_t id = 0u)
{
    assert(ddb);
    // completely invisible, so don't draw it at all
    if (ddb->GetAlpha() == 0)
        return;

    sprlist.push_back(SpriteListEntry(ddb, x, y, zorder, aabb, -1, id));
}

static void add_to_sprite_list(IDriverDependantBitmap* spp, int xx, int yy, int zorder, int id = -1)
{
    add_to_sprite_list(spp, xx, yy, RectWH(xx, yy, spp->GetWidth(), spp->GetHeight()), zorder);
}

// Sprite drawing order sorting function,
// where equal zorder is resolved by comparing optional IDs too.
static bool spritelistentry_less(const SpriteListEntry &e1, const SpriteListEntry &e2)
{
    return (e1.Z < e2.Z) ||
        ((e1.Z == e2.Z) && (e1.DrawIndex < e2.DrawIndex));
}

// copy the sorted sprites into the Things To Draw list
static void draw_sprite_list()
{
    std::sort(sprlist.begin(), sprlist.end(), spritelistentry_less);
    thingsToDrawList.insert(thingsToDrawList.end(), sprlist.begin(), sprlist.end());
}

// Push the gathered list of sprites into the active graphic renderer
void put_sprite_list_on_screen(bool in_room);
//
//------------------------------------------------------------------------

void repair_alpha_channel(Bitmap *dest, Bitmap *bgpic)
{
    // Repair the alpha channel, because sprites may have been drawn
    // over it by the buttons, etc
    int theWid = (dest->GetWidth() < bgpic->GetWidth()) ? dest->GetWidth() : bgpic->GetWidth();
    int theHit = (dest->GetHeight() < bgpic->GetHeight()) ? dest->GetHeight() : bgpic->GetHeight();
    for (int y = 0; y < theHit; y++) 
    {
        unsigned int *destination = ((unsigned int*)dest->GetScanLineForWriting(y));
        unsigned int *source = ((unsigned int*)bgpic->GetScanLineForWriting(y));
        for (int x = 0; x < theWid; x++) 
        {
            destination[x] |= (source[x] & 0xff000000);
        }
    }
}


// used by GUI renderer to draw images
// NOTE: use_alpha arg is for backward compatibility (legacy draw modes)
void draw_gui_sprite(Bitmap *ds, int pic, int x, int y, BlendMode blend_mode)
{
    draw_gui_sprite(ds, x, y, spriteset[pic], blend_mode);
}

void draw_gui_sprite(Bitmap *ds, int x, int y, Bitmap *sprite, BlendMode blend_mode, int alpha)
{
    if (alpha <= 0)
        return;

    const bool use_alpha = (ds->GetColorDepth() == 32);
    if (use_alpha)
    {
        GfxUtil::DrawSpriteBlend(ds, Point(x, y), sprite, blend_mode, alpha);
    }
    else
    {
        GfxUtil::DrawSpriteWithTransparency(ds, sprite, x, y, alpha);
    }
}

void draw_gui_sprite_flipped(Bitmap *ds, int pic, int x, int y, BlendMode blend_mode, GraphicFlip flip)
{
    draw_gui_sprite_flipped(ds, x, y, spriteset[pic],
        blend_mode, 0xFF, flip);
}

void draw_gui_sprite_flipped(Bitmap *ds, int x, int y, Bitmap *sprite,
    BlendMode blend_mode, int alpha, GraphicFlip flip)
{
    if (alpha <= 0)
        return;

    std::unique_ptr<Bitmap> tempspr;
    if (flip != kFlip_None)
    {
        tempspr.reset(new Bitmap(sprite->GetWidth(), sprite->GetHeight(), sprite->GetColorDepth()));
        tempspr->ClearTransparent();
        tempspr->FlipBlt(sprite, 0, 0, flip);
        sprite = tempspr.get();
    }

    if (ds->GetColorDepth() == 32) // ds has alpha?
    {
        GfxUtil::DrawSpriteBlend(ds, Point(x, y), sprite, blend_mode, alpha);
    }
    else
    {
        GfxUtil::DrawSpriteWithTransparency(ds, sprite, x, y, alpha);
    }
}

// Avoid freeing and reallocating the memory if possible
Bitmap *recycle_bitmap(Bitmap *bimp, int coldep, int wid, int hit, bool make_transparent)
{
    assert(wid > 0 && hit > 0);

    if (bimp != nullptr)
    {
        // same colour depth, width and height -> reuse
        if ((bimp->GetColorDepth() == coldep) && (bimp->GetWidth() == wid)
                && (bimp->GetHeight() == hit))
        {
            bimp->ResetClip();
            if (make_transparent)
            {
                bimp->ClearTransparent();
            }
            return bimp;
        }

        delete bimp;
    }
    bimp = make_transparent ? BitmapHelper::CreateTransparentBitmap(wid, hit,coldep) :
        BitmapHelper::CreateBitmap(wid, hit,coldep);
    return bimp;
}

void recycle_bitmap(std::unique_ptr<Common::Bitmap> &bimp, int coldep, int wid, int hit, bool make_transparent)
{
    bimp.reset(recycle_bitmap(bimp.release(), coldep, wid, hit, make_transparent));
}

// Allocates texture for the GUI
void recreate_drawobj_bitmap(Bitmap *&raw, IDriverDependantBitmap *&ddb, int width, int height, int rot_degrees)
{
    // Calculate all supported GUI transforms
    Size final_sz = drawstate.SoftwareRender ?
        RotateSize(Size(width, height), rot_degrees) :
        Size(width, height);

    if (raw && raw->GetSize() == final_sz)
        return; // all is fine
    delete raw;
    raw = CreateCompatBitmap(final_sz.Width, final_sz.Height);
    if (ddb != nullptr)
    {
        gfxDriver->DestroyDDB(ddb);
        ddb = nullptr;
    }
}

// Get the local tint at the specified X & Y co-ordinates, based on
// room regions and SetAmbientTint
// tint_amnt will be set to 0 if there is no tint enabled
// if this is the case, then light_lev holds the light level (0=none)
void get_local_tint(int xpp, int ypp, bool use_region_tint,
                    int *tint_amnt, int *tint_r, int *tint_g,
                    int *tint_b, int *tint_lit,
                    int *light_lev) {

    int tint_level = 0, light_level = 0;
    int tint_amount = 0;
    int tint_red = 0;
    int tint_green = 0;
    int tint_blue = 0;
    int tint_light = 255;

    if (use_region_tint) {
        int onRegion = 0;

        if ((play.ground_level_areas_disabled & GLED_EFFECTS) == 0) {
            // check if the player is on a region, to find its
            // light/tint level
            onRegion = GetRegionIDAtRoom(xpp, ypp, kHit_Interactable);
            if (onRegion == 0) {
                // when walking, he might just be off a walkable area
                onRegion = GetRegionIDAtRoom(xpp - 3, ypp, kHit_Interactable);
                if (onRegion == 0)
                    onRegion = GetRegionIDAtRoom(xpp + 3, ypp, kHit_Interactable);
                if (onRegion == 0)
                    onRegion = GetRegionIDAtRoom(xpp, ypp - 3, kHit_Interactable);
                if (onRegion == 0)
                    onRegion = GetRegionIDAtRoom(xpp, ypp + 3, kHit_Interactable);
            }
        }

        if ((onRegion > 0) && (onRegion < MAX_ROOM_REGIONS)) {
            light_level = thisroom.Regions[onRegion].Light;
            tint_level = thisroom.Regions[onRegion].Tint;
        }
        else if (onRegion <= 0) {
            light_level = thisroom.Regions[0].Light;
            tint_level = thisroom.Regions[0].Tint;
        }

        int tint_sat = (tint_level >> 24) & 0xFF;
        if ((game.color_depth == 1) || (tint_sat == 0))
            tint_level = 0;

        if (tint_level) {
            tint_red = (unsigned char)(tint_level & 0x000ff);
            tint_green = (unsigned char)((tint_level >> 8) & 0x000ff);
            tint_blue = (unsigned char)((tint_level >> 16) & 0x000ff);
            tint_amount = tint_sat;
            tint_light = light_level;
        }

        if (play.rtint_enabled)
        {
            if (play.rtint_level > 0)
            {
                // override with room tint
                tint_red = play.rtint_red;
                tint_green = play.rtint_green;
                tint_blue = play.rtint_blue;
                tint_amount = play.rtint_level;
                tint_light = play.rtint_light;
            }
            else
            {
                // override with room light level
                tint_amount = 0;
                light_level = play.rtint_light;
            }
        }
    }

    // copy to output parameters
    *tint_amnt = tint_amount;
    *tint_r = tint_red;
    *tint_g = tint_green;
    *tint_b = tint_blue;
    *tint_lit = tint_light;
    if (light_lev)
        *light_lev = light_level;
}



// Applies the specified RGB Tint or Light Level to the ObjTexture
// for hardware-accelerated renderer
static void apply_tint_or_light_ddb(ObjTexture &objtx, int light_level,
                         int tint_amount, int tint_red, int tint_green,
                         int tint_blue, int tint_light)
{
    objtx.Ddb->SetTint(tint_red, tint_green, tint_blue, (tint_amount * 256) / 100);

    if (tint_amount > 0)
    {
        if (tint_light == 0)  // luminance of 0 -- pass 1 to enable
            objtx.Ddb->SetLightLevel(1);
        else if (tint_light < 250)
            objtx.Ddb->SetLightLevel(tint_light);
        else
            objtx.Ddb->SetLightLevel(0);
    }
    else if (light_level != 0)
    {
        objtx.Ddb->SetLightLevel(GfxDef::Value100ToValue250(light_level) + 256);
    }
    else
    {
        objtx.Ddb->SetLightLevel(0);
    }
}

// Applies the specified RGB Tint or Light Level to the ObjTexture 'actsp'.
// Used for software render mode only.
static void apply_tint_or_light(ObjTexture &actsp, int light_level,
                         int tint_amount, int tint_red, int tint_green,
                         int tint_blue, int tint_light, int coldept,
                         Bitmap *blitFrom) {

 // In a 256-colour game, we cannot do tinting or lightening
 // (but we can do darkening, if light_level < 0)
 if (game.color_depth == 1) {
     if ((light_level > 0) || (tint_amount != 0))
         return;
 }

 // we can only do tint/light if the colour depths match
 if (game.GetColorDepth() == actsp.Bmp->GetColorDepth()) {
     std::unique_ptr<Bitmap> oldwas;
     // if the caller supplied a source bitmap, ->Blit from it
     // (used as a speed optimisation where possible)
     if (blitFrom) 
         oldwas.reset(blitFrom);
     // otherwise, make a new target bmp
     else {
         oldwas = std::move(actsp.Bmp);
         actsp.Bmp.reset(BitmapHelper::CreateBitmap(oldwas->GetWidth(), oldwas->GetHeight(), coldept));
     }
     Bitmap *active_spr = actsp.Bmp.get();

     if (tint_amount) {
         // It is an RGB tint
         tint_image(active_spr, oldwas.get(), tint_red, tint_green, tint_blue, tint_amount, tint_light);
     }
     else {
         // the RGB values passed to set_trans_blender decide whether it will darken
         // or lighten sprites ( <128=darken, >128=lighten). The parameter passed
         // to LitBlendBlt defines how much it will be darkened/lightened by.
         
         int lit_amnt;
         active_spr->FillTransparent();
         // It's a light level, not a tint
         if (game.color_depth == 1) {
             // 256-col
             lit_amnt = (250 - ((-light_level) * 5)/2);
         }
         else {
             // true-color
             if (light_level < 0)
                 set_my_trans_blender(8,8,8,0);
             else
                 set_my_trans_blender(248,248,248,0);
             lit_amnt = abs(light_level) * 2;
         }

         active_spr->LitBlendBlt(oldwas.get(), 0, 0, lit_amnt);
     }

     if (oldwas.get() == blitFrom)
         oldwas.release();

 }
 else if (blitFrom) {
     // sprite colour depth != game colour depth, so don't try and tint
     // but we do need to do something, so copy the source
     Bitmap *active_spr = actsp.Bmp.get();
     active_spr->Blit(blitFrom, 0, 0, 0, 0, active_spr->GetWidth(), active_spr->GetHeight());
 }

}

// Generates a transformed sprite, using src image and parameters;
// * if transformation is necessary - writes into dst and returns dst;
// * if no transformation is necessary - simply returns src;
// Used for software render mode only.
static Bitmap *transform_sprite(Bitmap *src, std::unique_ptr<Bitmap> &dst,
    std::unique_ptr<Bitmap> (&transform_bmp)[2],
    const Size &scale_sz, float rotation = 0.f, GraphicFlip flip = Common::kFlip_None)
{
    assert(!scale_sz.IsNull());

    if ((src->GetSize() == scale_sz) && (rotation == 0.f) && (flip == kFlip_None) )
        return src; // No transform: return source image

    std::unique_ptr<Bitmap> &scale_bmp  = transform_bmp[0];
    std::unique_ptr<Bitmap> &rot_bmp    = transform_bmp[1];

    Bitmap *use_src = src;
    Size dst_sz = scale_sz;
    if (rotation != 0.f)
    {
        // Rotate the future scale size, as it will need to accomodate
        dst_sz = RotateSize(dst_sz, rotation);
        // Calculate rotated size of the source image, and do RotateBlt
        const Size src_sz = Size(use_src->GetWidth(), use_src->GetHeight());
        const Size rot_sz = RotateSize(use_src->GetSize(), rotation);
        recycle_bitmap(rot_bmp, use_src->GetColorDepth(), rot_sz.Width, rot_sz.Height, true);
        // If only ONE flip is requested, then inverse the rotation
        if (flip == kFlip_Horizontal || flip == kFlip_Vertical)
            rotation = -rotation;
        // ( + width%2 fixes one pixel offset problem )
        rot_bmp->RotateBlt(use_src, rot_sz.Width / 2 + rot_sz.Width % 2, rot_sz.Height / 2,
            src_sz.Width / 2, src_sz.Height / 2, rotation); // clockwise
        use_src = rot_bmp.get();
    }

    recycle_bitmap(dst, src->GetColorDepth(), dst_sz.Width, dst_sz.Height, true);
    if (src->GetSize() != dst_sz)
    {
        // If scaled: first scale then optionally flip
        // 8-bit support: ensure that anti-aliasing routines have a palette
        // to use for mapping while faded out.
        // FIXME: investigate if this may be moved out and not repeated, or at least passed as a parameter!
        const bool do_select_palette = (in_new_room != kEnterRoom_None)
            && play.ShouldAASprites() && (src->GetColorDepth() == 1);
        if (do_select_palette)
            select_palette(palette);

        if (flip != kFlip_None)
        {
            // TODO: "flip self" function could have allowed to optimize this
            recycle_bitmap(scale_bmp, use_src->GetColorDepth(), dst_sz.Width, dst_sz.Height, true);
            if (play.ShouldAASprites() && (src->GetColorDepth() < 32))
                scale_bmp->AAStretchBlt(use_src, RectWH(dst_sz), kBitmap_Transparency);
            else
                scale_bmp->StretchBlt(use_src, RectWH(dst_sz), kBitmap_Transparency);
            dst->FlipBlt(scale_bmp.get(), 0, 0, flip);
        }
        else
        {
            if (play.ShouldAASprites() && (src->GetColorDepth() < 32))
                dst->AAStretchBlt(use_src, RectWH(dst_sz), kBitmap_Transparency);
            else
                dst->StretchBlt(use_src, RectWH(dst_sz), kBitmap_Transparency);
        }

        if (do_select_palette)
            unselect_palette();
    }
    else
    {
        // If not scaled, then simply blit flipped or plainly
        dst->FlipBlt(use_src, 0, 0, flip);
    }
    return dst.get(); // return transformed result
}

// Draws the specified 'sppic' sprite onto ObjTexture 'actsp' at the specified
// width and height, and flips the sprite if necessary.
// If any transformation was necessary, then writes the result into ObjTexture.
// Returns if any transformation was done.
// Used for software render mode only.
static bool transform_sprite(ObjTexture &actsp, int sppic, const Size &scale_sz, 
                          float rotation, GraphicFlip flip)
{
    Bitmap *src = spriteset[sppic];
    Bitmap *result = transform_sprite(src, actsp.Bmp, actsp.TempBmp, scale_sz, rotation, flip);
    return result != src;
}

// Prepares the ObjTexture 'actsp' for an arbitrary room entity.
// Records visual parameters in ObjectCache 'objsav'.
// Returns true if actsp's raw image was not changed and actsps is still
// intact from last time; false otherwise, which means that the raw bitmap
// was redrawn.
// Hardware-accelerated renderers always return true, because they do not
// require preparing the raw bitmap.
// Except if alwaysUseSoftware is set, in which case even HW renderers
// construct the image in software mode as well.
static bool construct_object_gfx(const ViewFrame *vf, int pic,
    const Size &scale_size,
    int tint_flags, // OBJF_* flags related to using tint and light fx
    const ObjectCache &objsrc, // source item to acquire values from
    ObjectCache &objsav, // cache item to use
    ObjTexture &actsp, // object texture to draw upon
    bool optimize_by_position, // allow to optimize walk-behind merging using object's pos
    bool force_software)
{
    const bool use_hw_transform = !force_software && !drawstate.SoftwareRender;

    int tint_red, tint_green, tint_blue;
    int tint_level, tint_light, light_level;
    tint_red = tint_green = tint_blue = tint_level = tint_light = light_level = 0;

    if (tint_flags & OBJF_HASTINT)
    {
        // object specific tint, use it
        tint_red = objsrc.tintr;
        tint_green = objsrc.tintg;
        tint_blue = objsrc.tintb;
        tint_level = objsrc.tintamnt;
        tint_light = objsrc.tintlight;
        light_level = 0;
    }
    else if (tint_flags & OBJF_HASLIGHT)
    {
        light_level = objsrc.tintlight;
    }
    else
    {
        // get the ambient or region tint
        get_local_tint(objsrc.x, objsrc.y, (tint_flags & OBJF_USEREGIONTINTS) != 0,
            &tint_level, &tint_red, &tint_green, &tint_blue,
            &tint_light, &light_level);
    }

    // check whether the image should be flipped
    GraphicFlip use_flip = kFlip_None;
    int specialpic = pic;
    if (vf && (vf->pic == pic) && GfxDef::FlagsHaveFlip(vf->flags))
    {
        use_flip = GfxDef::GetFlipFromFlags(vf->flags);
        specialpic = -pic;
    }

    actsp.SpriteID = pic; // for texture sharing

    // Hardware accelerated mode: always use original sprite and apply texture transform
    if (use_hw_transform)
    {
        // HW acceleration
        const bool is_texture_intact =
            (objsav.sppic == specialpic) && !actsp.IsChangeNotified();
        objsav.sppic = specialpic;
        objsav.tintamnt = tint_level;
        objsav.tintr = tint_red;
        objsav.tintg = tint_green;
        objsav.tintb = tint_blue;
        objsav.tintlight = tint_light;
        objsav.lightlev = light_level;
        objsav.zoom = objsrc.zoom;
        objsav.rotation = objsrc.rotation;
        objsav.pivotx = objsrc.pivotx;
        objsav.pivoty = objsrc.pivoty;
        objsav.flip = use_flip;
        return is_texture_intact;
    }

    //
    // Software mode below
    //
    // They want to draw it in software mode with the hw driver, so force a redraw (???)
    if (!drawstate.SoftwareRender)
    {
        objsav.sppic = INT32_MIN;
    }

    // If we have the image cached, use it
    if ((objsav.image != nullptr) &&
        (objsav.sppic == specialpic) &&
        // not a dynamic sprite, or not sprite modified lately
        (!actsp.IsChangeNotified()) &&
        (objsav.tintamnt == tint_level) &&
        (objsav.tintlight == tint_light) &&
        (objsav.tintr == tint_red) &&
        (objsav.tintg == tint_green) &&
        (objsav.tintb == tint_blue) &&
        (objsav.lightlev == light_level) &&
        (objsav.zoom == objsrc.zoom) &&
        (objsav.rotation == objsrc.rotation) &&
        (objsav.pivotx == objsrc.pivotx) &&
        (objsav.pivoty == objsrc.pivoty) &&
        (objsav.flip == use_flip))
    {
        // If the image is the same, we can use it cached
        if ((drawstate.WalkBehindMethod != DrawOverCharSprite) &&
            (actsp.Bmp != nullptr))
        {
            return true;
        }
        // Check if the X & Y co-ords are the same, too -- if so, there
        // is scope for further optimisations
        if (optimize_by_position &&
            (objsav.x == objsrc.x) &&
            (objsav.y == objsrc.y) &&
            (actsp.Bmp != nullptr) &&
            (walk_behind_baselines_changed == 0))
        {
            return true;
        }
        recycle_bitmap(actsp.Bmp, objsav.image->GetColorDepth(), objsav.image->GetWidth(), objsav.image->GetHeight());
        actsp.Bmp->Blit(objsav.image.get(), 0, 0);
        return false; // image was modified
    }

    // Not cached, so draw the image
    Bitmap *sprite = spriteset[pic];
    const int coldept = sprite->GetColorDepth();
    const int src_sprwidth = sprite->GetWidth();
    const int src_sprheight = sprite->GetHeight();
    // draw the base sprite, scaled and flipped as appropriate
    bool actsps_used = transform_sprite(actsp, pic, scale_size, objsrc.rotation, use_flip);
    if (!actsps_used)
    {
        // ensure actsps exists // CHECKME: why do we need this in hardware accel mode too?
        recycle_bitmap(actsp.Bmp, coldept, src_sprwidth, src_sprheight);
    }

    // apply tints or lightenings where appropriate, else just copy the source bitmap
    if ((tint_level > 0) || (light_level != 0))
    {
        // direct read from source bitmap, where possible
        Bitmap *blit_from = nullptr;
        if (!actsps_used)
            blit_from = sprite;

        apply_tint_or_light(actsp, light_level, tint_level, tint_red,
            tint_green, tint_blue, tint_light, coldept,
            blit_from);
    }
    else if (!actsps_used)
    {
        // no scaling, flipping or tinting was done, so just blit it normally
        actsp.Bmp->Blit(sprite, 0, 0);
    }

    // Create the cached image and store it
    recycle_bitmap(objsav.image, actsp.Bmp->GetColorDepth(), actsp.Bmp->GetWidth(), actsp.Bmp->GetHeight());
    objsav.image->Blit(actsp.Bmp.get(), 0, 0);
    objsav.in_use = true;
    objsav.sppic = specialpic;
    objsav.tintamnt = tint_level;
    objsav.tintr = tint_red;
    objsav.tintg = tint_green;
    objsav.tintb = tint_blue;
    objsav.tintlight = tint_light;
    objsav.lightlev = light_level;
    objsav.zoom = objsrc.zoom;
    objsav.rotation = objsrc.rotation;
    objsav.pivotx = objsrc.pivotx;
    objsav.pivoty = objsrc.pivoty;
    objsav.flip = use_flip;
    objsav.x = objsrc.x;
    objsav.y = objsrc.y;
    return false; // image was modified
}

// Do last time setup to the ObjTexture 'actsp', prepare the final texture.
// Applies walk-behinds to an object's raw bitmap if necessary (software mode);
// update the object's texture from the sprite if necessary,
// apply texture parameters from ObjectCache 'objsav'.
// - atx and aty are coordinates of the top-left object's corner in the room;
// - usebasel is object's z-order, it may be modified within the function;
// TODO: possibly makes sense to split this function into parts later.
void prepare_and_add_object_gfx(
    const ObjectCache &objsav,
    ObjTexture &actsp, bool actsp_modified,
    const Size &scale_size,
    int atx, int aty, int &usebasel, bool use_walkbehinds,
    Pointf origin, int transparency, BlendMode blend_mode, int shader_id, bool hw_accel)
{
    // Handle the walk-behinds, according to the WalkBehindMethod.
    // This potentially may edit actsp's raw bitmap if actsp_modified is set.
    if (use_walkbehinds)
    {
        // Only merge sprite with the walk-behinds in software mode
        if ((drawstate.WalkBehindMethod == DrawOverCharSprite) && (actsp_modified))
        {
            walkbehinds_cropout(actsp.Bmp.get(), atx, aty, usebasel);
        }
    }
    else
    {
        // Ignore walk-behinds by shifting baseline to a larger value
        // CHECKME: may this fail if WB somehow got larger than room baseline?
        if (drawstate.WalkBehindMethod == DrawAsSeparateSprite)
        {
            usebasel += thisroom.Height;
        }
    }

    // Sync object texture with the raw sprite bitmap.
    if ((actsp.Ddb == nullptr) || (actsp_modified))
    {
        sync_object_texture(actsp);
#if (AGS_PLATFORM_DEBUG)
        actsp.Ddb->SetTag(objsav.tag);
#endif
    }

    // Now when we have a ready texture, assign texture properties
    // (transform, effects, and so forth)
    assert(actsp.Ddb);
    actsp.Ddb->SetOrigin(origin.X, origin.Y);
    if (hw_accel)
    {
        actsp.Ddb->SetStretch(scale_size.Width, scale_size.Height);
        actsp.Ddb->SetRotation(objsav.rotation);
        actsp.Ddb->SetPivot(objsav.pivotx, objsav.pivoty);
        actsp.Ddb->SetFlip(objsav.flip);
        apply_tint_or_light_ddb(actsp, objsav.lightlev, objsav.tintamnt, objsav.tintr, objsav.tintg, objsav.tintb, objsav.tintlight);
    }

    actsp.Ddb->SetAlpha(GfxDef::LegacyTrans255ToAlpha255(transparency));
    actsp.Ddb->SetBlendMode(blend_mode);
    actsp.Ddb->SetShader(shaderInstances[shader_id]);
}

// Prepares a actsps element for RoomObject; updates object cache.
// Software mode draws an actual bitmap in actsp, hardware mode only
// assigns parameters, which may further be assigned to a texture.
bool construct_object_gfx(int objid, bool force_software)
{
    const RoomObject &obj = objs[objid];
    const int sprite_id = spriteset.DoesSpriteExist(obj.num) ? obj.num : 0;

    ObjectCache objsrc(sprite_id, obj.tint_r, obj.tint_g, obj.tint_b,
        obj.tint_level, obj.tint_light, 0 /* skip */, obj.zoom, obj.rotation,
        kFlip_None /* skip */, obj.x, obj.y);
    objsrc.pivotx = obj.pivot.X + (static_cast<float>(obj.pivot_offset.X) / obj.width);
    objsrc.pivoty = obj.pivot.Y + (static_cast<float>(obj.pivot_offset.Y) / obj.height);

    return construct_object_gfx(
        (obj.view != UINT16_MAX) ? &views[obj.view].loops[obj.loop].frames[obj.frame] : nullptr,
        sprite_id,
        Size(obj.width, obj.height),
        obj.flags & OBJF_TINTLIGHTMASK,
        objsrc,
        objcache[objid],
        actsps[objid],
        true,
        force_software);
}

void prepare_objects_for_drawing()
{
    set_our_eip(32);
    const bool hw_accel = !drawstate.SoftwareRender;

    for (uint32_t objid = 0; objid < croom->numobj; ++objid)
    {
        const RoomObject &obj = objs[objid];
        if (!obj.is_displayed())
            continue; // disabled or invisible
        if ((obj.x >= thisroom.Width) || (obj.y < 1))
            continue; // offscreen

        eip_guinum = objid;
        const ObjectCache &objsav = objcache[objid];
        ObjTexture &actsp = actsps[objid];

        // we must use actual image's top-left position here
        const Rect &aabb = obj.GetGraphicSpace().AABB();
        const int imgx = aabb.Left;
        const int imgy = aabb.Top;
        int usebasel = obj.get_baseline();

        // Generate raw bitmap in ObjTexture and store parameters in ObjectCache.
        const bool actsp_modified = !construct_object_gfx(objid, false);
        // Prepare the object texture
        prepare_and_add_object_gfx(objsav, actsp, actsp_modified,
            Size(obj.width, obj.height), imgx, imgy, usebasel,
            (obj.flags & OBJF_NOWALKBEHINDS) == 0,
            obj.spr_anchor, obj.transparent, obj.blend_mode, obj.shader_id, hw_accel);
        // Finally, add the texture to the draw list
        // FIXME: find a way to achieve this without manually coding scaling of the offset here;
        // also see fixme comment to GraphicSpace struct.
        // FIXME: can't we just use anything saved (e.g. when updating GraphicSpace) here?
        // why do we have to recalculate these offsets in multiple places?!!
        const int objx = obj.x + (obj.frame_xoff + obj.spr_offset.X) * obj.zoom / 100;
        const int objy = obj.y + (obj.frame_yoff + obj.spr_offset.Y) * obj.zoom / 100;
        add_to_sprite_list(actsp.Ddb, objx, objy, aabb, usebasel, actsp.DrawIndex);
    }
}



// Draws srcimg onto destimg, tinting to the specified level
// Totally overwrites the contents of the destination image
void tint_image (Bitmap *ds, Bitmap *srcimg, int red, int grn, int blu, int light_level, int luminance) {

    if ((srcimg->GetColorDepth() != ds->GetColorDepth()) ||
        (srcimg->GetColorDepth() <= 8)) {
            debug_script_warn("Image tint failed - images must both be same color depth and not 8-bit");
            // the caller expects something to have been copied
            ds->Blit(srcimg, 0, 0, 0, 0, srcimg->GetWidth(), srcimg->GetHeight());
            return;
    }

    // For performance reasons, we have a seperate blender for
    // when light is being adjusted and when it is not.
    // If luminance >= 250, then normal brightness, otherwise darken
    if (luminance >= 250)
        set_blender_mode(nullptr, nullptr, _myblender_color32, red, grn, blu, 0);
    else
        set_blender_mode(nullptr, nullptr, _myblender_color32_light, red, grn, blu, 0);

    if (light_level >= 100) {
        // fully colourised
        ds->FillTransparent();
        ds->LitBlendBlt(srcimg, 0, 0, luminance);
    }
    else {
        // light_level is between -100 and 100 normally; 0-100 in
        // this case when it's a RGB tint
        light_level = GfxDef::Value100ToValue250(light_level);

        // Copy the image to the new bitmap
        ds->Blit(srcimg, 0, 0, 0, 0, srcimg->GetWidth(), srcimg->GetHeight());
        // Render the colourised image to a temporary bitmap,
        // then transparently draw it over the original image
        Bitmap *finaltarget = BitmapHelper::CreateTransparentBitmap(srcimg->GetWidth(), srcimg->GetHeight(), srcimg->GetColorDepth());
        finaltarget->LitBlendBlt(srcimg, 0, 0, luminance);

        // customized trans blender to preserve alpha channel
        set_my_trans_blender (0, 0, 0, light_level);
        ds->TransBlendBlt (finaltarget, 0, 0);
        delete finaltarget;
    }
}


// Prepares a actsps element for Character; updates character cache.
// Software mode draws an actual bitmap in actsp, hardware mode only
// assigns parameters, which may further be assigned to a texture.
bool construct_char_gfx(int charid, bool force_software)
{
    const CharacterInfo &chin = game.chars[charid];
    const CharacterExtras &chex = charextra[charid];
    const ViewFrame *vf = &views[chin.view].loops[chin.loop].frames[chin.frame];
    const int pic = spriteset.DoesSpriteExist(vf->pic) ? vf->pic : 0;

    ObjectCache chsrc(pic, chex.tint_r, chex.tint_g, chex.tint_b,
        chex.tint_level, chex.tint_light, 0 /* skip */, chex.zoom, chex.rotation,
        kFlip_None /* skip */, chin.x, chin.y);
    chsrc.pivotx = chex.pivot.X + (static_cast<float>(chex.pivot_offset.X) / chex.width);
    chsrc.pivoty = chex.pivot.Y + (static_cast<float>(chex.pivot_offset.Y) / chex.height);

    return construct_object_gfx(
        vf,
        pic,
        Size(chex.width, chex.height),
        CharFlagsToObjFlags(chin.flags) & OBJF_TINTLIGHTMASK,
        chsrc,
        charcache[charid],
        actsps[charid + ACTSP_OBJSOFF],
        false, // characters cannot optimize by pos, probably because of z coord and view offsets (?)
        force_software);
}

void prepare_characters_for_drawing()
{
    set_our_eip(33);
    const bool hw_accel = !drawstate.SoftwareRender;

    // draw characters
    for (int charid = 0; charid < game.numcharacters; ++charid)
    {
        const CharacterInfo &chin = game.chars[charid];
        if (!chin.is_displayed())
            continue; // disabled or not visible
        if (chin.room != displayed_room)
            continue; // in another room

        eip_guinum = charid;
        const CharacterExtras &chex = charextra[charid];
        const ObjectCache &chsav = charcache[charid];
        ObjTexture &actsp = actsps[charid + ACTSP_OBJSOFF];

        // we must use actual image's top-left position here
        const Rect &aabb = chex.GetGraphicSpace().AABB();
        const int imgx = aabb.Left;
        const int imgy = aabb.Top;
        int usebasel = chin.get_baseline();

        // Generate raw bitmap in ObjTexture and store parameters in ObjectCache.
        const bool actsp_modified = !construct_char_gfx(charid, false);
        // Prepare the object texture
        prepare_and_add_object_gfx(chsav, actsp, actsp_modified,
            Size(chex.width, chex.height), imgx, imgy, usebasel,
            (chin.flags & CHF_NOWALKBEHINDS) == 0,
            chex.eff_anchor, chin.transparency, chex.blend_mode, chex.shader_id, hw_accel);
#if (AGS_PLATFORM_DEBUG)
        actsp.Ddb->SetTag(String::FromFormat("CHAR%d:%s", chin.index_id, chin.scrname.GetCStr()));
#endif
        // Finally, add the texture to the draw list
        // FIXME: find a way to achieve this without manually coding scaling of the offset here;
        // also see fixme comment to GraphicSpace struct.
        // FIXME: can't we just use anything saved (e.g. when updating GraphicSpace) here?
        // why do we have to recalculate these offsets in multiple places?!!
        const int charx = chin.x + (chex.frame_xoff + chex.eff_offset.X) * chex.zoom_offs / 100;
        const int chary = chin.y + (-chin.z + chex.frame_yoff + chex.eff_offset.Y) * chex.zoom_offs / 100;
        add_to_sprite_list(actsp.Ddb, charx, chary, aabb, usebasel, actsp.DrawIndex);
    }
}

Bitmap *get_cached_character_image(int charid)
{
    return actsps[charid + ACTSP_OBJSOFF].Bmp.get();
}

Bitmap *get_cached_object_image(int objid)
{
    return actsps[objid].Bmp.get();
}

void add_walkbehind_image(size_t index, Common::Bitmap *bmp, int x, int y)
{
    if (walkbehindobj.size() <= index)
        walkbehindobj.resize(index + 1);
    walkbehindobj[index].Bmp.reset(); // don't store bitmap if added this way
    walkbehindobj[index].Ddb = recycle_ddb_bitmap(walkbehindobj[index].Ddb, bmp);
    walkbehindobj[index].Pos = Point(x, y);
}


// Add active room overlays to the sprite list
static void add_roomovers_for_drawing()
{
    auto &overs = get_overlays();
    for (auto &over : overs)
    {
        if (over.GetID() < 0) continue; // empty slot
        if (!over.IsRoomLayer()) continue; // not a room layer
        if (!over.IsVisible()) continue; // not visible
        if (over.GetTransparency() == 255) continue; // skip fully transparent
        const Point draw_pos = over.GetDrawPos();
        add_to_sprite_list(overtxs[over.GetID()].Ddb, draw_pos.X, draw_pos.Y,
            over.GetGraphicSpace().AABB(), over.GetZOrder(), overtxs[over.GetID()].DrawIndex);
    }
}

// Compiles a list of room sprites (characters, objects, background)
void prepare_room_sprites()
{
    // Background sprite is required for the non-software renderers always,
    // and for software renderer in case there are overlapping viewports.
    // Note that software DDB is just a tiny wrapper around bitmap, so overhead is negligible.
    if (current_background_is_dirty || !roomBackgroundBmp)
    {
        roomBackgroundBmp =
            recycle_ddb_bitmap(roomBackgroundBmp, thisroom.BgImages[play.bg_frame].get(), true /*opaque*/);
    }
    if (drawstate.FullFrameRedraw)
    {
        if (current_background_is_dirty || walkBehindsCachedForBgNum != play.bg_frame)
        {
            if (drawstate.WalkBehindMethod == DrawAsSeparateSprite)
            {
                walkbehinds_generate_sprites();
            }
        }
        roomBackgroundBmp->SetShader(shaderInstances[croom->GetBgShaderID()]);
        add_thing_to_draw(roomBackgroundBmp, 0, 0);
    }
    current_background_is_dirty = false; // Note this is only place where this flag is checked

    clear_sprite_list();

    if ((debug_flags & DBG_NOOBJECTS) == 0)
    {
        prepare_objects_for_drawing();
        prepare_characters_for_drawing();
        add_roomovers_for_drawing();

        if ((debug_flags & DBG_NODRAWSPRITES) == 0)
        {
            set_our_eip(34);

            if (drawstate.WalkBehindMethod == DrawAsSeparateSprite)
            {
                for (size_t wb = 1 /* 0 is "no area" */;
                    (wb < MAX_WALK_BEHINDS) && (wb < walkbehindobj.size()); ++wb)
                {
                    const auto &wbobj = walkbehindobj[wb];
                    if (wbobj.Ddb)
                    {
                        add_to_sprite_list(wbobj.Ddb, wbobj.Pos.X, wbobj.Pos.Y,
                            croom->walkbehind_base[wb], 0u);
                        // when baselines are equal, walk-behinds must be sorted back, so draw index = 0
                    }
                }
            }

            if (pl_any_want_hook(kPluginEvt_PreScreenDraw))
                add_render_stage(kPluginEvt_PreScreenDraw);

            draw_sprite_list();
        }
    }
    set_our_eip(36);

    // Debug room overlay
    update_room_debug();
    if ((debugRoomMask != kRoomAreaNone) && debugRoomMaskObj.Ddb)
        add_thing_to_draw(debugRoomMaskObj.Ddb, 0, 0);
    if ((debugMoveListChar >= 0) && debugMoveListObj.Ddb)
        add_thing_to_draw(debugMoveListObj.Ddb, 0, 0);

    if (pl_any_want_hook(kPluginEvt_PostRoomDraw))
        add_render_stage(kPluginEvt_PostRoomDraw);
}

// Draws the black surface behind (or rather between) the room viewports
void draw_preroom_background()
{
    if (drawstate.FullFrameRedraw)
        return;
    update_black_invreg_and_reset(gfxDriver->GetMemoryBackBuffer());
}

// Draws the room background on the given surface.
//
// NOTE that this is **strictly** for software rendering.
// ds is a full game screen surface, and roomcam_surface is a surface for drawing room camera content to.
// ds and roomcam_surface may be the same bitmap.
// no_transform flag tells to copy dirty regions on roomcam_surface without any coordinate conversion
// whatsoever.
static PBitmap draw_room_background(const Viewport *view)
{
    set_our_eip(31);

    // For the sake of software renderer, if there is any kind of camera transform required
    // except screen offset, we tell it to draw on separate bitmap first with zero transformation.
    // There have been few reasons for this in the past, primary being that Allegro does not support
    // StretchBlt between different colour depths, but that one may be not relevant now.
    // See Also: comment inside ALSoftwareGraphicsDriver::RenderToBackBuffer().
    const int view_index = view->GetID();
    Bitmap *ds = gfxDriver->GetMemoryBackBuffer();
    // If separate bitmap was prepared for this view/camera pair then use it, draw untransformed
    // and blit transformed whole surface later.
    const bool draw_to_camsurf = CameraDrawData[view_index].Frame != nullptr;
    Bitmap *roomcam_surface = draw_to_camsurf ? CameraDrawData[view_index].Frame.get() : ds;
    {
        // For software renderer: copy dirty rects onto the virtual screen.
        // TODO: that would be SUPER NICE to reorganize the code and move this operation into SoftwareGraphicDriver somehow.
        // Because basically we duplicate sprite batch transform here.

        auto camera = view->GetCamera();
        set_invalidrects_cameraoffs(view_index, camera->GetRect().Left, camera->GetRect().Top);

        // TODO: (by CJ)
        // the following line takes up to 50% of the game CPU time at
        // high resolutions and colour depths - if we can optimise it
        // somehow, significant performance gains to be had
        update_room_invreg_and_reset(view_index, roomcam_surface, thisroom.BgImages[play.bg_frame].get(), draw_to_camsurf);
    }

    return CameraDrawData[view_index].Frame;
}


struct DrawFPS
{
    IDriverDependantBitmap* ddb = nullptr;
    std::unique_ptr<Bitmap> bmp;
    int font = -1; // in case normal font changes at runtime
} gl_DrawFPS;

void dispose_engine_overlay()
{
    gl_DrawFPS.bmp.reset();
    if (gl_DrawFPS.ddb)
        gfxDriver->DestroyDDB(gl_DrawFPS.ddb);
    gl_DrawFPS.ddb = nullptr;
    gl_DrawFPS.font = -1;
}

void draw_fps(const Rect &viewport)
{
    // We may be at preload pic display, where nor game updates neither re-renders are run.
    if (!is_runtime_set())
        return;

    const int font = FONT_NORMAL;
    auto &fpsDisplay = gl_DrawFPS.bmp;
    if (fpsDisplay == nullptr || gl_DrawFPS.font != font)
    {
        recycle_bitmap(fpsDisplay, game.GetColorDepth(), viewport.GetWidth(), (get_font_surface_height_outlined(font) + 5));
        gl_DrawFPS.font = font;
    }

    fpsDisplay->ClearTransparent();
    const color_t text_color = GUI::GetStandardColorForBitmap(14);
    char base_buffer[20];
    if (!isTimerFpsMaxed())
    {
        snprintf(base_buffer, sizeof(base_buffer), "%d", frames_per_second);
    }
    else
    {
        snprintf(base_buffer, sizeof(base_buffer), "unlimited");
    }

    char fps_buffer[60];
    // Don't display fps if we don't have enough information (because loop count was just reset)
    const float fps = get_real_fps();
    const uint32_t time_ms = get_runtime_ms();
    const uint32_t loopcounter = get_loop_counter();
    if (!std::isnan(fps))
    {
        snprintf(fps_buffer, sizeof(fps_buffer), "FPS: %2.1f / %s", fps, base_buffer);
    }
    else
    {
        snprintf(fps_buffer, sizeof(fps_buffer), "FPS: --.- / %s", base_buffer);
    }
    char loop_buffer[128];
    snprintf(loop_buffer, sizeof(loop_buffer), "Loop %u Time %.2f", loopcounter, time_ms * 0.001f);

    int text_off = get_font_surface_vextent(font).first; // TODO: a generic function that accounts for this?
    wouttext_outline(fpsDisplay.get(), 1, 1 - text_off, font, text_color, fps_buffer);
    wouttext_outline(fpsDisplay.get(), viewport.GetWidth() / 2, 1 - text_off, font, text_color, loop_buffer);

    gl_DrawFPS.ddb = recycle_ddb_bitmap(gl_DrawFPS.ddb, gl_DrawFPS.bmp.get());
    int yp = viewport.GetHeight() - fpsDisplay->GetHeight();
    gfxDriver->DrawSprite(1, yp, gl_DrawFPS.ddb);
    invalidate_sprite_glob(1, yp, gl_DrawFPS.ddb);
}

// Draw GUI controls as separate sprites, each on their own texture
static void construct_guictrl_tex(GUIMain &gui)
{
    if (GUI::ShouldSkipControls(&gui))
        return; // don't draw GUI controls

    int draw_index = guiobjddbref[gui.GetID()];
    for (int i = 0; i < gui.GetControlCount(); ++i, ++draw_index)
    {
        GUIControl *obj = gui.GetControl(i);
        if (!GUI::IsGUIVisible(obj) || // not visible, or hidden by disabled state
            (obj->GetSize().IsNull()))
            continue;
        if (!obj->HasChanged())
            continue;

        auto &objbg = guiobjbg[draw_index];
        Rect obj_surf = obj->CalcGraphicRect(GUI::Options.ClipControls);
        recycle_bitmap(objbg.Bmp, game.GetColorDepth(), obj_surf.GetWidth(), obj_surf.GetHeight(), true);
        obj->Draw(objbg.Bmp.get(), -obj_surf.Left, -obj_surf.Top);

        sync_object_texture(objbg);
        objbg.Off = Point(obj_surf.GetLT());
        obj->ClearChanged();
    }
}

// Push gui bg & controls textures for the render to the corresponding render target
static void draw_gui_controls_batch(int gui_id)
{
    auto *gui_rtex =  gui_render_tex[gui_id];
    assert(gui_rtex);
    const auto &gui = guis[gui_id];
    auto *gui_bg = guibg[gui_id].Ddb;
    // Create a sub-batch
    gfxDriver->BeginSpriteBatch(gui_rtex, RectWH(0, 0, gui_bg->GetWidth(), gui_bg->GetHeight()),
        SpriteTransform(), kFlip_None);
    // Add GUI itself
    gfxDriver->DrawSprite(0, 0, gui_bg);

    // Don't draw child controls at all if disabled with kGuiDis_Blackout style
    if (GUI::ShouldSkipControls(&gui))
    {
        gfxDriver->EndSpriteBatch();
        return;
    }

    // Add all the GUI controls
    const int draw_index = guiobjddbref[gui_id];
    for (const auto &obj_id : gui.GetControlsDrawOrder())
    {
        GUIControl *obj = gui.GetControl(obj_id);
        if (!GUI::IsGUIVisible(obj) || // not visible, or hidden by disabled state
            (obj->GetSize().IsNull()))
            continue;

        const auto &obj_tx = guiobjbg[draw_index + obj_id];
        auto *obj_ddb = obj_tx.Ddb;
        assert(obj_ddb); // Test for missing texture, might happen if not marked for update
        if (!obj_ddb) continue;
        obj_ddb->SetAlpha(GfxDef::LegacyTrans255ToAlpha255(obj->GetTransparency()));
        obj_ddb->SetBlendMode(obj->GetBlendMode());
        obj_ddb->SetOrigin(0.f, 0.f);
        obj_ddb->SetStretch(obj_ddb->GetWidth() * obj->GetScale().X, obj_ddb->GetHeight() * obj->GetScale().Y);
        obj_ddb->SetRotation(obj->GetRotation());
        obj_ddb->SetShader(shaderInstances[obj->GetShaderID()]);
        // FIXME: find a way to achieve this without manually coding scaling of the offset here;
        // also see fixme comment to GraphicSpace struct.
        const int objx = obj->GetX() + obj_tx.Off.X * obj->GetScale().X;
        const int objy = obj->GetY() + obj_tx.Off.Y * obj->GetScale().Y;
        gfxDriver->DrawSprite(objx, objy, obj_ddb);
    }
    gfxDriver->EndSpriteBatch();
}

// Draw GUI and overlays of all kinds, anything outside the room space
void draw_gui_and_overlays()
{
    if(pl_any_want_hook(kPluginEvt_PreGUIDraw))
        gfxDriver->AddRenderEvent(kPluginEvt_PreGUIDraw, 0); // render stage

    clear_sprite_list();

    const bool is_3d_render = !drawstate.SoftwareRender;
    const bool draw_controls_as_textures = is_3d_render;

    // Add overlays
    auto &overs = get_overlays();
    for (auto &over : overs)
    {
        if (over.GetID() < 0) continue; // empty slot
        if (over.IsRoomLayer()) continue; // not a ui layer
        if (!over.IsVisible()) continue; // not visible
        if (over.GetTransparency() == 255) continue; // skip fully transparent
        const Point draw_pos = over.GetDrawPos();
        add_to_sprite_list(overtxs[over.GetID()].Ddb, draw_pos.X, draw_pos.Y,
            over.GetGraphicSpace().AABB(), over.GetZOrder(), overtxs[over.GetID()].DrawIndex);
    }

    // Add GUIs
    set_our_eip(35);
    if (((debug_flags & DBG_NOIFACE)==0) && (displayed_room >= 0)) {
        GUI::Options.GreyOutInvWindow = play.inventory_greys_out;

        set_our_eip(37);
        // Prepare and update GUI textures
        {
            for (int index = 0; index < game.numgui; ++index)
            {
                auto &gui = guis[index];
                if (!gui.IsDisplayed()) continue; // not on screen
                if (!gui.HasChanged() && !gui.HasControlsChanged()) continue; // no changes: no need to update image
                if (gui.GetTransparency() == 255) continue; // 100% transparent

                eip_guinum = index;
                set_our_eip(372);
                Bitmap *guibg_final = guibg[index].Bmp.get();
                const bool draw_with_controls = !draw_controls_as_textures;
                if (gui.HasChanged() || (draw_with_controls && gui.HasControlsChanged()))
                {
                    auto &gbg = guibg[index];
                    Bitmap *bmp = gbg.Bmp.release();
                    recreate_drawobj_bitmap(bmp, gbg.Ddb, gui.GetWidth(), gui.GetHeight(), gui.GetRotation());
                    gbg.Bmp.reset(bmp);
                    Bitmap *guibg_final = gbg.Bmp.get();
                    Bitmap *draw_at = guibg_final;
                    // For software drawing, if GUI requires visual transformation,
                    // then we first draw normal GUI on a helper surface, then blit
                    // that surface to the final bitmap
                    if (!is_3d_render && gui.GetRotation() != 0.f)
                    {
                        guihelpbg[index].reset(
                            recycle_bitmap(guihelpbg[index].release(), game.GetColorDepth(), gui.GetWidth(), gui.GetHeight()));
                        draw_at = guihelpbg[index].get();
                    }

                    draw_at->ResetClip();
                    draw_at->ClearTransparent();
                    if (draw_with_controls)
                        gui.DrawWithControls(draw_at);
                    else
                        gui.DrawSelf(draw_at);

                    if (draw_at != guibg_final)
                    {
                        guibg_final->ClearTransparent();
                        if (gui.GetRotation() != 0.f)
                        {
                            const int dst_w = guibg_final->GetWidth();
                            const int dst_h = guibg_final->GetHeight();
                            // (+ width%2 fixes one pixel offset problem)
                            guibg_final->RotateBlt(draw_at, dst_w / 2 + dst_w % 2, dst_h / 2,
                                gui.GetWidth() / 2, gui.GetHeight() / 2, gui.GetRotation()); // clockwise
                        }
                        else
                        {
                            guibg_final->StretchBlt(draw_at, RectWH(guibg_final->GetSize()));
                        }
                    }

                    sync_object_texture(gbg);
#if (AGS_PLATFORM_DEBUG)
                    gbg.Ddb->SetTag(String::FromFormat("GUI%d:%s", gui.GetID(), gui.GetName().GetCStr()));
#endif
                }
                
                set_our_eip(373);
                // Update control textures, if they have changed themselves
                if (draw_controls_as_textures && gui.HasControlsChanged())
                {
                    construct_guictrl_tex(gui);
                }

                set_our_eip(374);
                gui.ClearChanged();
            }
        }
        set_our_eip(38);
        // Draw the GUIs
        for (int index = 0; index < game.numgui; ++index)
        {
            GUIMain &gui = guis[index];
            // Don't draw GUI if it's not on, or it's a "GUIs Turn Off When Disabled" state
            if (!GUI::IsGUIVisible(&gui))
                continue;
            if (gui.GetTransparency() == 255)
                continue; // 100% transparent

            auto *gui_ddb = guibg[index].Ddb;
            assert(gui_ddb); // Test for missing texture, might happen if not marked for update
            if (!gui_ddb) continue;
            if (draw_controls_as_textures)
            {
                gui_render_tex[index] = recycle_render_target(gui_render_tex[index],
                    gui_ddb->GetWidth(), gui_ddb->GetHeight(), gui_ddb->GetColorDepth(), false);
                // Render control textures onto the GUI texture
                draw_gui_controls_batch(index);
                // Replace gui bg ddb with a render target texture,
                // and push it to the sprite list instead
                gui_ddb = gui_render_tex[index];
            }
            gui_ddb->SetAlpha(GfxDef::LegacyTrans255ToAlpha255(gui.GetTransparency()));
            gui_ddb->SetBlendMode(gui.GetBlendMode());
            gui_ddb->SetShader(shaderInstances[gui.GetShaderID()]);
            gui_ddb->SetOrigin(0.f, 0.f);
            gui_ddb->SetStretch(gui.GetWidth() * gui.GetScale().X, gui.GetHeight() * gui.GetScale().Y);
            gui_ddb->SetRotation(gui.GetRotation());
            add_to_sprite_list(gui_ddb, gui.GetX(), gui.GetY(),
                gui.GetGraphicSpace().AABB(), gui.GetZOrder(), guibg[index].DrawIndex);
        }
    }

    // Move the resulting sprlist with guis and overlays to render
    draw_sprite_list();
    put_sprite_list_on_screen(false);
    set_our_eip(1099);
}

// Push the gathered list of sprites into the active graphic renderer
void put_sprite_list_on_screen(bool in_room)
{
    for (const auto &t : thingsToDrawList)
    {
        assert(t.DDB || (t.RenderStage >= 0));
        if (t.DDB)
        {
            if (!t.DDB->IsValid())
                continue; // skip empty DDBs
            if (t.DDB->GetAlpha() == 0)
                continue; // skip completely invisible things
            // mark the image's region as dirty
            invalidate_sprite(t.AABB.Left, t.AABB.Top, t.DDB, in_room);
            // push to the graphics driver
            gfxDriver->DrawSprite(t.X, t.Y, t.AABB.Left, t.AABB.Top, t.DDB);
        }
        else if (t.RenderStage >= 0)
        {
            // meta entry to run the plugin hook
            gfxDriver->AddRenderEvent(t.RenderStage, 0);
        }
    }

    set_our_eip(1100);
}

bool GfxDriverSpriteEvtCallback(int evt, intptr_t data)
{
    if (displayed_room < 0)
    {
        // if no room loaded, various stuff won't be initialized yet
        return false;
    }
    return (pl_run_plugin_hooks(evt, data) != 0);
}

void GfxDriverOnInitCallback(void *data)
{
    pl_run_plugin_init_gfx_hooks(gfxDriver->GetDriverID(), data);
}

// WARNING: rendering rooms as textures currently prevents "render sprites at screen resolution"
//#define RENDER_ROOMS_AS_TEXTURES (1)

// Renders room viewport: hardware gfx driver version
static void construct_roomview_hw(const Viewport *viewport)
{
    assert(viewport->GetID() < CameraDrawData.size());
    Camera *camera = viewport->GetCamera().get();
    const Rect &view_rc = viewport->GetRect();
    const Rect &cam_rc = camera->GetRect();

    auto& cam_data = CameraDrawData[viewport->GetID()];
    const int mask_sprite = viewport->GetMaskSprite();
    const bool masked = mask_sprite != 0;

    if (masked)
    {
        if (mask_sprite < 0 || !spriteset.DoesSpriteExist(mask_sprite))
            return;

        if (!cam_data.MaskDdb ||
            cam_data.MaskDdb->GetRefID() != static_cast<uint32_t>(mask_sprite))
        {
            auto mask_texture = texturecache.GetOrLoad(mask_sprite, nullptr, false);
            if (!mask_texture)
                return;

            if (cam_data.MaskDdb)
                cam_data.MaskDdb->AttachData(mask_texture, kTxFlags_None);
            else
                cam_data.MaskDdb = gfxDriver->CreateDDB(mask_texture, kTxFlags_None);
        }
    }

    // TODO: streamline this render switch, will need some modification in gfx drivers
    const bool render_room_as_texture =
        masked || viewport->GetShaderID() > 0 || camera->GetShaderID() > 0;

    if (render_room_as_texture)
    {
        const SpriteTransform cam_trans(-cam_rc.Left, -cam_rc.Top, 1.f, 1.f,
            camera->GetRotation(), camera->GetEffectivePivot());

        cam_data.CamRenderTarget = recycle_render_target(cam_data.CamRenderTarget,
            cam_rc.GetWidth(), cam_rc.GetHeight(), game.GetColorDepth());
        gfxDriver->BeginSpriteBatch(cam_data.CamRenderTarget, Rect(), cam_trans, kFlip_None, RENDER_BATCH_ROOM_LAYER);
        gfxDriver->SetStageScreen(cam_rc.GetSize(), cam_rc.Left, cam_rc.Top);
        // Put all the accumulated room sprites onto the viewport texture
        put_sprite_list_on_screen(true);
        gfxDriver->EndSpriteBatch();

        IDriverDependantBitmap *final_cam_ddb = cam_data.CamRenderTarget;
        int final_shader = viewport->GetShaderID() > 0 ? viewport->GetShaderID() : camera->GetShaderID();

        // Optional camera post-fx, done if both viewport's and camera's shaders are set
        if (viewport->GetShaderID() > 0 && camera->GetShaderID() > 0)
        {
            cam_data.ViewRenderTarget = recycle_render_target(cam_data.ViewRenderTarget,
                cam_rc.GetWidth(), cam_rc.GetHeight(), game.GetColorDepth());
            gfxDriver->BeginSpriteBatch(cam_data.ViewRenderTarget, Rect(), SpriteTransform(), kFlip_None, RENDER_BATCH_ROOM_LAYER);
            cam_data.CamRenderTarget->SetStretch(cam_rc.GetWidth(), cam_rc.GetHeight());
            cam_data.CamRenderTarget->SetShader(shaderInstances[camera->GetShaderID()]);
            gfxDriver->DrawSprite(0, 0, cam_data.CamRenderTarget);
            gfxDriver->EndSpriteBatch();

            final_cam_ddb = cam_data.ViewRenderTarget;
        }

        // Now render the camera texture itself, scaling to the viewport size,
        // and using final shader (either viewport's or camera's, depending on which shaders are set).
        final_cam_ddb->SetStretch(view_rc.GetWidth(), view_rc.GetHeight());
        final_cam_ddb->SetShader(get_shader_instance(final_shader));

        if (masked)
        {
            // Render the viewport into a separate texture.
            cam_data.MaskRenderTarget = recycle_render_target(
                cam_data.MaskRenderTarget,
                view_rc.GetWidth(), view_rc.GetHeight(),
                game.GetColorDepth());

            gfxDriver->BeginSpriteBatch(cam_data.MaskRenderTarget,
                Rect(), SpriteTransform(), kFlip_None, RENDER_BATCH_ROOM_LAYER);

            gfxDriver->DrawSprite(0, 0, final_cam_ddb);

            // Multiply the rendered viewport by the mask sprite's alpha.
            cam_data.MaskDdb->SetStretch(view_rc.GetWidth(), view_rc.GetHeight());
            cam_data.MaskDdb->SetBlendMode(kBlend_MultiplyAlpha);
            gfxDriver->DrawSprite(0, 0, cam_data.MaskDdb);

            gfxDriver->EndSpriteBatch();

            gfxDriver->DrawSprite(view_rc.Left, view_rc.Top,
                cam_data.MaskRenderTarget);
        }
        else
        {
            gfxDriver->DrawSprite(view_rc.Left, view_rc.Top, final_cam_ddb);
        }
    }
    else
    {
        const float view_sx = (float)view_rc.GetWidth() / (float)cam_rc.GetWidth();
        const float view_sy = (float)view_rc.GetHeight() / (float)cam_rc.GetHeight();
        const SpriteTransform view_trans(view_rc.Left, view_rc.Top, 1.f, 1.f);
        const SpriteTransform cam_trans(-cam_rc.Left, -cam_rc.Top, view_sx, view_sy,
            camera->GetRotation(), camera->GetEffectivePivot());

        gfxDriver->BeginSpriteBatch(view_rc, view_trans, RENDER_BATCH_ROOM_LAYER);
        gfxDriver->BeginSpriteBatch(Rect(), cam_trans, cam_rc.GetSize());
        gfxDriver->SetStageScreen(cam_rc.GetSize(), cam_rc.Left, cam_rc.Top);
        put_sprite_list_on_screen(true);
        gfxDriver->EndSpriteBatch();
        gfxDriver->EndSpriteBatch();
    }
}

// Renders room viewport: software gfx driver version
static void construct_roomview_sw(const Viewport *viewport)
{
    assert(viewport->GetID() < CameraDrawData.size());
    Camera *camera = viewport->GetCamera().get();
    const Rect &view_rc = viewport->GetRect();
    const Rect &cam_rc = camera->GetRect();

    PBitmap mask;
    const int mask_sprite = viewport->GetMaskSprite();
    if (mask_sprite != 0)
    {
        if (mask_sprite < 0 || !spriteset.DoesSpriteExist(mask_sprite))
            return;

        const Bitmap* mask_source = spriteset[mask_sprite];
        if (!mask_source)
            return;

        mask.reset(BitmapHelper::CreateBitmapCopy(mask_source));
        if (!mask)
            return;
    }

    const Rect view_p = view_rc;
    const float view_sx = (float)view_rc.GetWidth() / (float)cam_rc.GetWidth();
    const float view_sy = (float)view_rc.GetHeight() / (float)cam_rc.GetHeight();
    const SpriteTransform view_trans(view_rc.Left, view_rc.Top, view_sx, view_sy);
    const SpriteTransform cam_trans(-cam_rc.Left, -cam_rc.Top, 1.f, 1.f,
                                    camera->GetRotation(), Point(cam_rc.GetWidth() / 2, cam_rc.GetHeight() / 2));

    // For software renderer - combine viewport and camera in one batch,
    // due to how the room drawing is implemented currently in the software mode.
    // TODO: review this later?
    if (mask)
        gfxDriver->BeginMaskedSpriteBatch(view_p, view_trans, mask, RENDER_BATCH_ROOM_LAYER);
    else
        gfxDriver->BeginSpriteBatch(view_p, view_trans, RENDER_BATCH_ROOM_LAYER);

    if (CameraDrawData[viewport->GetID()].Frame == nullptr && CameraDrawData[viewport->GetID()].IsOverlap)
    { // room background is prepended to the sprite stack
      // TODO: here's why we have blit whole piece of background now:
      // if we draw directly to the virtual screen overlapping another
      // viewport, then we'd have to also mark and repaint every our
      // region located directly over their dirty regions. That would
      // require to update regions up the stack, converting their
      // coordinates (cam1 -> screen -> cam2).
      // It's not clear whether this is worth the effort, but if it is,
      // then we'd need to optimise view/cam data first.
        gfxDriver->BeginSpriteBatch(Rect(), cam_trans);
        gfxDriver->DrawSprite(0, 0, roomBackgroundBmp);
    }
    else
    { // room background is drawn by dirty rects system
        PBitmap bg_surface = draw_room_background(viewport);
        gfxDriver->BeginSpriteBatch(Rect(), cam_trans, kFlip_None, bg_surface);
    }
    put_sprite_list_on_screen(true);
    gfxDriver->EndSpriteBatch();
    gfxDriver->EndSpriteBatch();
}

// Schedule room rendering: background, objects, characters
static void construct_room_view()
{
    if (!drawstate.FullFrameRedraw)
    {
        // Restore the background beneath masked viewports before compositing.
        for (const auto &viewport : play.GetRoomViewportsZOrdered())
        {
            if (!viewport->IsVisible() || !viewport->GetCamera() ||
                viewport->GetMaskSprite() == 0)
                continue;

            const Rect rc = play.GetRoomViewportAbs(viewport->GetID());
            invalidate_rect_global(rc.Left, rc.Top, rc.Right, rc.Bottom, true);
        }
    }

    draw_preroom_background();
    prepare_room_sprites();
    // reset the Baselines Changed flag now that we've drawn stuff
    walk_behind_baselines_changed = 0;

    for (const auto &viewport : play.GetRoomViewportsZOrdered())
    {
        if (!viewport->IsVisible())
            continue;
        if (!viewport->GetCamera())
            continue;

        if (drawstate.FullFrameRedraw)
        {
            construct_roomview_hw(viewport.get());
        }
        else
        {
            construct_roomview_sw(viewport.get());
        }
    }

    clear_draw_list();
}

// Schedule ui rendering
static void construct_ui_view()
{
    gfxDriver->BeginSpriteBatch(play.GetUIViewport(), SpriteTransform(), RENDER_BATCH_UI_LAYER);
    draw_gui_and_overlays();
    gfxDriver->EndSpriteBatch();
    clear_draw_list();
}

// Prepares overlay textures;
// but does not put them on screen yet - that's done in respective construct_*_view functions
static void construct_overlays()
{
    const bool is_software_mode = drawstate.SoftwareRender;
    const bool crop_walkbehinds = (drawstate.WalkBehindMethod == DrawOverCharSprite);

    auto &overs = get_overlays();
    if (overtxs.size() < overs.size())
    {
        overtxs.resize(overs.size());
        if (is_software_mode)
            overcache.resize(overs.size(), Point(INT32_MIN, INT32_MIN));
    }

    // TODO: an iterator that goes over only valid elements
    for (size_t i = 0; i < overs.size(); ++i)
    {
        if (overs.IsFree(i)) continue; // empty slot
        auto &over = overs[i];
        if (!over.IsVisible()) continue; // not visible
        if (over.GetTransparency() == 255) continue; // skip fully transparent

        auto &overtx = overtxs[i];
        bool has_changed = over.HasChanged();
        over.UpdateGraphicSpace();
        // If walk behinds are drawn over the cached object sprite, then check if positions were updated
        if (crop_walkbehinds && over.IsRoomLayer())
        {
            const Point draw_pos = over.GetGraphicSpace().TopLeft();
            has_changed |= (draw_pos.X != overcache[i].X || draw_pos.Y != overcache[i].Y);
            overcache[i].X = draw_pos.X; overcache[i].Y = draw_pos.Y;
        }

        // Test if must recache the unloaded sprite in software mode
        has_changed |= (is_software_mode && spriteset.IsAssetUnloaded(over.GetSpriteNum()));

        if (has_changed || overtx.IsChangeNotified())
        {
            overtx.SpriteID = over.GetSpriteNum();
            // For software mode - prepare transformed bitmap if necessary;
            // for hardware-accelerated - use the sprite ID if possible, to avoid redundant sprite load
            // TODO: find a way to unify this code with the character & object ObjTexture preparation;
            // they use practically same approach, except of different fields cache.
            Bitmap *use_bmp = nullptr;
            if (is_software_mode)
            {
                use_bmp = transform_sprite(over.GetImage(), overtx.Bmp, overtx.TempBmp, over.GetScaledSize(), over.GetRotation(), over.GetFlip());
                if (crop_walkbehinds && over.IsRoomLayer())
                {
                    auto &use_cache = overtx.Bmp;
                    if (use_bmp != use_cache.get())
                    {
                        recycle_bitmap(use_cache, use_bmp->GetColorDepth(), use_bmp->GetWidth(), use_bmp->GetHeight(), true);
                        use_cache->Blit(use_bmp);
                    }
                    const Point draw_pos = over.GetGraphicSpace().TopLeft();
                    walkbehinds_cropout(use_cache.get(), draw_pos.X, draw_pos.Y, over.GetZOrder());
                    use_bmp = use_cache.get();
                }
                if (over.HasLightLevel() || over.HasTint())
                {
                    apply_tint_or_light(overtx, over.GetTintLight() * over.HasLightLevel(), over.GetTintLevel(), over.GetTintR(), over.GetTintG(), over.GetTintB(), over.GetTintLight(),
                        use_bmp->GetColorDepth(), use_bmp);
                }
            }

            sync_object_texture(overtx);
#if (AGS_PLATFORM_DEBUG)
            overtx.Ddb->SetTag(String::FromFormat("OVER%d", over.GetID()));
#endif
            over.ClearChanged();
        }

        assert(overtx.Ddb); // Test for missing texture, might happen if not marked for update
        if (!overtx.Ddb) continue;
        overtx.Ddb->SetOrigin(over.GetSpriteAnchor().X, over.GetSpriteAnchor().Y);
        overtx.Ddb->SetStretch(over.GetScaledWidth(), over.GetScaledHeight());
        overtx.Ddb->SetFlip(over.GetFlip());
        overtx.Ddb->SetRotation(over.GetRotation());
        const auto pivot = over.GetEffectivePivot();
        overtx.Ddb->SetPivot(pivot.X, pivot.Y);
        overtx.Ddb->SetAlpha(GfxDef::LegacyTrans255ToAlpha255(over.GetTransparency()));
        overtx.Ddb->SetBlendMode(over.GetBlendMode());
        overtx.Ddb->SetShader(shaderInstances[over.GetShaderID()]);
        apply_tint_or_light_ddb(overtx, over.GetTintLight() * over.HasLightLevel(), over.GetTintLevel(), over.GetTintR(), over.GetTintG(), over.GetTintB(), over.GetTintLight());
    }
}

void construct_game_scene(bool full_redraw)
{
    set_our_eip(3);

    // React to changes to viewports and cameras (possibly from script) just before the render
    play.UpdateViewports();

    gfxDriver->RenderSpritesAtScreenResolution(usetup.RenderAtScreenRes);

    pl_run_plugin_hooks(kPluginEvt_PreRender, 0);

    // Possible reasons to invalidate whole screen for the software renderer
    if (full_redraw || play.screen_tint > 0 || play.shakesc_length > 0)
        invalidate_screen();

    // Overlays may be both in rooms and ui layer, prepare their textures beforehand
    construct_overlays();

    // Begin with the parent scene node, defining global offset and flip
    gfxDriver->BeginSpriteBatch(play.GetMainViewport(),
        play.GetGlobalTransform(drawstate.FullFrameRedraw),
        (GraphicFlip)play.screen_flipped);

    // Stage: room viewports
    if (!play.screen_is_faded_out && play.complete_overlay_on == 0)
    {
        if (displayed_room >= 0)
        {
            construct_room_view();
        }
        else if (!drawstate.FullFrameRedraw)
        {
            // black it out so we don't get cursor trails
            // TODO: this is possible to do with dirty rects system now too (it can paint black rects outside of room viewport)
            gfxDriver->GetMemoryBackBuffer()->Fill(0);
        }
    }

    set_our_eip(4);

    // Stage: UI overlay
    if (!play.screen_is_faded_out)
    {
        construct_ui_view();
    }

    // End the parent scene node
    gfxDriver->EndSpriteBatch();

    gfxDriver->SetScreenShader(shaderInstances[play.GetScreenShaderID()]);
}

void construct_game_screen_overlay(bool draw_cursor)
{
    gfxDriver->BeginSpriteBatch(play.GetMainViewport(),
            play.GetGlobalTransform(drawstate.FullFrameRedraw),
            (GraphicFlip)play.screen_flipped);
    if (pl_any_want_hook(kPluginEvt_PostScreenDraw))
    {
        gfxDriver->AddRenderEvent(kPluginEvt_PostScreenDraw, 0);
    }

    // Mouse cursor
    if ((!play.screen_is_faded_out) && draw_cursor && play.ShouldDrawMouseCursor())
    {
        if (cursor_gstate.HasChanged() || cursor_tx.IsChangeNotified() ||
            // Test if must recache the unloaded sprite in software mode
            (drawstate.SoftwareRender && (cursor_gstate.GetSpriteNum() >= 0) && spriteset.IsAssetUnloaded(cursor_gstate.GetSpriteNum())))
        {
            cursor_tx.SpriteID = cursor_gstate.GetSpriteNum();
            if (cursor_tx.SpriteID != UINT32_MAX)
                sync_object_texture(cursor_tx);
            else
                cursor_tx.Ddb = recycle_ddb_bitmap(cursor_tx.Ddb, cursor_gstate.GetImage());
            cursor_gstate.ClearChanged();
        }

        assert(cursor_tx.Ddb); // Test for missing texture, might happen if not marked for update
        if (cursor_tx.Ddb)
        {
            cursor_tx.Ddb->SetShader(shaderInstances[play.GetCursorShaderID()]);

            // Exclusive sub-batch for mouse cursor, to let filter it out (CHECKME later?)
            gfxDriver->BeginSpriteBatch(Rect(), SpriteTransform(), kFlip_None, nullptr, RENDER_BATCH_MOUSE_CURSOR);
            gfxDriver->DrawSprite(mousex - mouse_hotx, mousey - mouse_hoty, cursor_tx.Ddb);
            invalidate_sprite(mousex - mouse_hotx, mousey - mouse_hoty, cursor_tx.Ddb, false);
            gfxDriver->EndSpriteBatch();
        }
    }

    // Full screen tint fx, covers everything except for fade fx(?) and engine overlay
    if ((play.screen_tint >= 1) && (!play.screen_is_faded_out))
        gfxDriver->SetScreenTint(play.screen_tint & 0xff, (play.screen_tint >> 8) & 0xff, (play.screen_tint >> 16) & 0xff);
    gfxDriver->EndSpriteBatch();

    // For hardware-accelerated renderers: legacy letterbox and global screen fade effect
    if (drawstate.FullFrameRedraw)
    {
        gfxDriver->BeginSpriteBatch(play.GetMainViewport(), SpriteTransform());
        // Stage: legacy letterbox mode borders
        if (!play.screen_is_faded_out)
            render_black_borders();
        // Stage: full screen fade fx
        if (play.screen_is_faded_out)
            gfxDriver->SetScreenFade(play.fade_to_red, play.fade_to_green, play.fade_to_blue);
        gfxDriver->EndSpriteBatch();
    }
}

void construct_engine_overlay()
{
    const Rect &viewport = RectWH(game.GetGameRes());
    gfxDriver->BeginSpriteBatch(viewport, SpriteTransform(), kFlip_None, nullptr, RENDER_BATCH_ENGINE_OVERLAY);

    if (display_fps != kFPS_Hide)
        draw_fps(viewport);

    gfxDriver->EndSpriteBatch();
}

void update_shakescreen()
{
    // TODO: unify blocking and non-blocking shake update
    play.shake_screen_yoff = 0;
    if (play.shakesc_length > 0)
    {
        if ((get_loop_counter() % play.shakesc_delay) < (play.shakesc_delay / 2))
            play.shake_screen_yoff = play.shakesc_amount;
    }
}

RoomAreaMask get_room_mask_debugmode()
{
    return debugRoomMask;
}

void debug_draw_room_mask(RoomAreaMask mask)
{
    debugRoomMask = mask;
    if (mask == kRoomAreaNone)
        return;

    Bitmap *bmp;
    switch (mask)
    {
    case kRoomAreaHotspot: bmp = thisroom.HotspotMask.get(); break;
    case kRoomAreaWalkBehind: bmp = thisroom.WalkBehindMask.get(); break;
    case kRoomAreaWalkable: bmp = prepare_walkable_areas(-1); break;
    case kRoomAreaRegion: bmp = thisroom.RegionMask.get(); break;
    default: return;
    }

    const int fin_width = thisroom.Width;
    const int fin_height = thisroom.Height;
    // Software mode scaling
    // note we don't use transparency in software mode - may be slow in hi-res games
    if (drawstate.SoftwareRender &&
        (mask != kRoomAreaWalkBehind) &&
        (bmp->GetSize() != Size(fin_width, fin_height)))
    {
        recycle_bitmap(debugRoomMaskObj.Bmp, bmp->GetColorDepth(), fin_width, fin_height);
        debugRoomMaskObj.Bmp->StretchBlt(bmp, RectWH(debugRoomMaskObj.Bmp->GetSize()));
        bmp = debugRoomMaskObj.Bmp.get();
    }

    debugRoomMaskObj.Ddb = recycle_ddb_bitmap(debugRoomMaskObj.Ddb, bmp, true /*opaque*/);
    debugRoomMaskObj.Ddb->SetAlpha(150);
    debugRoomMaskObj.Ddb->SetStretch(fin_width, fin_height);
}

void debug_draw_movelist(int charnum)
{
    debugMoveListChar = charnum;
}

void update_room_debug()
{
    if (debugRoomMask == kRoomAreaWalkable)
    {
        debug_draw_room_mask(debugRoomMask);
    }
    if (debugMoveListChar >= 0)
    {
        const int mult = drawstate.SoftwareRender ? 1 : thisroom.MaskResolution;
        const int fin_width = thisroom.Width;
        const int fin_height = thisroom.Height;
        if (drawstate.SoftwareRender)
            recycle_bitmap(debugMoveListObj.Bmp, game.GetColorDepth(),
                fin_width, fin_height, true);
        else
            recycle_bitmap(debugMoveListObj.Bmp, game.GetColorDepth(),
                thisroom.WalkAreaMask->GetWidth(), thisroom.WalkAreaMask->GetHeight(), true);

        if (game.chars[debugMoveListChar].is_moving())
        {
            int mlsnum = game.chars[debugMoveListChar].get_movelist_id();
            const MoveList &cmls = *get_movelist(mlsnum);
            for (uint32_t i = 0; i < cmls.GetNumStages() - 1; i++) {
                int srcx = cmls.GetStagePos(i).X;
                int srcy = cmls.GetStagePos(i).Y;
                int targetx = cmls.GetStagePos(i + 1).X;
                int targety = cmls.GetStagePos(i + 1).Y;
                debugMoveListObj.Bmp->DrawLine(Line(srcx / mult, srcy / mult, targetx / mult, targety / mult),
                    GUI::GetStandardColorForBitmap(i + 1));
            }
        }
        sync_object_texture(debugMoveListObj);
        debugMoveListObj.Ddb->SetAlpha(150);
        debugMoveListObj.Ddb->SetStretch(fin_width, fin_height);
    }
}

// Draw everything 
void render_graphics(IDriverDependantBitmap *extraBitmap, int extraX, int extraY)
{
    // Don't render if skipping cutscene
    if (play.fast_forward)
        return;
    // Don't render if we've just entered new room and are before fade-in
    if (in_new_room != kEnterRoom_None)
        return;

    // TODO: find out if it's okay to move shake to update function
    update_shakescreen();

    // Disable spritecache's auto disposal for the duration of render;
    // this prevents sprites getting deleted while they are part of the draw lists.
    spriteset.EnableAutoFreeMem(false);

    gfxDriver->ClearDrawLists();
    construct_game_scene(false);
    set_our_eip(5);
    // TODO: extraBitmap is a hack, used to place an additional gui element
    // on top of the screen. Normally this should be a part of the game UI stage.
    if (extraBitmap != nullptr)
    {
        gfxDriver->BeginSpriteBatch(play.GetMainViewport(), play.GetGlobalTransform(drawstate.FullFrameRedraw), (GraphicFlip)play.screen_flipped);
        invalidate_sprite(extraX, extraY, extraBitmap, false);
        gfxDriver->DrawSprite(extraX, extraY, extraBitmap);
        gfxDriver->EndSpriteBatch();
    }
    construct_game_screen_overlay(!in_room_transition);
    render_to_screen();

    spriteset.EnableAutoFreeMem(true);

    if (!play.screen_is_faded_out) {
        // always update the palette, regardless of whether the plugin
        // vetos the screen update
        if (bg_just_changed) {
            setpal();
            bg_just_changed = 0;
        }
    }
}
