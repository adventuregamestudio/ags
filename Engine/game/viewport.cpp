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
#include <algorithm>
#include <cmath>
#include "ac/draw.h"
#include "ac/dynamicsprite.h"
#include "ac/gamestate.h"
#include "ac/spritecache.h"
#include "gfx/bitmap.h"
#include "debug/debug_log.h"
#include "game/roomstruct.h"
#include "game/viewport.h"

using namespace AGS::Common;

// FIXME: don't use global variables here, have access to a GameState or some kind of a camera manager etc
extern int displayed_room;
extern RoomStruct thisroom;
extern SpriteCache spriteset;

void Camera::SetID(int id)
{
    _id = id;
}

// Returns Room camera position and size (in room coordinates)
const Rect &Camera::GetRect() const
{
    return _position;
}

void Camera::SetRestrictToRoom(bool restrict)
{
    _isRestrictToRoom = restrict;
    // Update position if restricted
    if (_isRestrictToRoom)
    {
        SetAt(_position.Left, _position.Top);
        SetSize(_position.GetSize());
    }
}

// Sets explicit room camera's orthographic size
void Camera::SetSize(const Size cam_size)
{
    const Size real_room_sz = (displayed_room >= 0 && (thisroom.Width > 0 && thisroom.Height > 0)) ?
        Size(thisroom.Width, thisroom.Height) :
        Size(INT32_MAX, INT32_MAX);

    const Size real_size = Size::Clamp(cam_size, Size(1, 1),
        ShouldClampToRoom() ? real_room_sz : Size(INT32_MAX, INT32_MAX));
    if (_position.GetWidth() == real_size.Width && _position.GetHeight() == real_size.Height)
        return;

    _position.SetWidth(real_size.Width);
    _position.SetHeight(real_size.Height);
    // Readjust restricted cameras in case they went off-room after size changed
    if (ShouldClampToRoom())
    {
        int x = Math::Clamp(_position.Left, 0, thisroom.Width - _position.GetWidth());
        int y = Math::Clamp(_position.Top, 0, thisroom.Height - _position.GetHeight());
        if (_position.Left != x || _position.Top != y)
        {
            _position.MoveTo(Point(x, y));
            _hasChangedPosition = true;
        }
    }
    AdjustTransformations();
    _hasChangedSize = true;
}

// Puts room camera to the new location in the room
void Camera::SetAt(int x, int y)
{
    if (ShouldClampToRoom())
    {
        const Size real_room_sz = (displayed_room >= 0 && (thisroom.Width > 0 && thisroom.Height > 0)) ?
            Size(thisroom.Width, thisroom.Height) :
            Size(INT32_MAX, INT32_MAX);
        x = Math::Clamp(x, 0, real_room_sz.Width - _position.GetWidth());
        y = Math::Clamp(y, 0, real_room_sz.Height - _position.GetHeight());
    }

    if (_position.Left == x && _position.Top == y)
        return;

    _position.MoveTo(Point(x, y));
    AdjustTransformations();
    _hasChangedPosition = true;
}

float Camera::GetRotation() const
{
    return _rotation;
}

void Camera::SetRotation(float degrees)
{
    _rotation = Math::ClampAngle360(degrees);
    AdjustTransformations();
    _hasChangedSize = true;
}

Pointf Camera::GetPivot() const
{
    return _pivot;
}

void Camera::SetPivot(const Pointf &pivot)
{
    _pivot = pivot;
    AdjustTransformations();
    _hasChangedPosition = true; // changing pivot shifts camera but does not change the rotation angle
}

Point Camera::GetPivotOffset() const
{
    return _pivotOff;
}

void Camera::SetPivotOffset(const Point &pivot_off)
{
    _pivotOff = pivot_off;
    AdjustTransformations();
    _hasChangedPosition = true; // changing pivot shifts camera but does not change the rotation angle
}

Pointf Camera::GetEffectivePivot() const
{
    return _pivot +
        Pointf((static_cast<float>(_pivotOff.X) / _position.GetWidth()),
               (static_cast<float>(_pivotOff.Y) / _position.GetHeight()));
}

void Camera::AdjustTransformations()
{
    for (auto vp = _viewportRefs.begin(); vp != _viewportRefs.end(); ++vp)
    {
        auto locked_vp = vp->lock();
        if (locked_vp)
            locked_vp->AdjustTransformation();
    }
}

// Tells if camera is currently locked at custom position
bool Camera::IsLocked() const
{
    return _locked;
}

bool Camera::IsRestrictedToRoom() const
{
    return _isRestrictToRoom;
}

// Locks room camera at its current position
void Camera::Lock()
{
    if (!_locked)
    {
        debug_script_log("Room camera pos locked");
        _locked = true;
    }
}

// Similar to SetAt, but also locks camera preventing it from following player character
void Camera::LockAt(int x, int y)
{
    if (!_locked || _position.Left != x || _position.Top != y)
    {
        const Point old_pos = _position.GetLT();
        SetAt(x, y);
        _locked = true;
        if (old_pos != _position.GetLT())
            debug_script_log("Room camera pos locked to %d,%d (request %d,%d)", _position.Left, _position.Top, x, y);
    }
}

// Releases camera lock, letting it follow player character
void Camera::Release()
{
    if (_locked)
    {
        _locked = false;
        debug_script_log("Room camera pos released");
    }
}

// Link this camera to a new viewport; this does not unlink any linked ones
void Camera::LinkToViewport(ViewportRef viewport)
{
    auto new_locked = viewport.lock();
    if (!new_locked)
        return;
    for (auto vp = _viewportRefs.begin(); vp != _viewportRefs.end(); ++vp)
    {
        auto old_locked = vp->lock();
        if (old_locked->GetID() == new_locked->GetID())
            return;
    }
    _viewportRefs.push_back(viewport);
}

// Unlinks this camera from a given viewport; does nothing if link did not exist
void Camera::UnlinkFromViewport(int id)
{
    for (auto vp = _viewportRefs.begin(); vp != _viewportRefs.end(); ++vp)
    {
        auto locked = vp->lock();
        if (locked && locked->GetID() == id)
        {
            _viewportRefs.erase(vp);
            return;
        }
    }
}

const std::vector<ViewportRef> &Camera::GetLinkedViewports() const
{
    return _viewportRefs;
}

void Viewport::SetID(int id)
{
    _id = id;
}

void Viewport::SetRect(const Rect &rc)
{
    // TODO: consider allowing size 0,0, in which case viewport is considered not visible
    Size fix_size = rc.GetSize().IsNull() ? Size(1, 1) : rc.GetSize();
    Rect new_pos = RectWH(rc.Left, rc.Top, fix_size.Width, fix_size.Height);
    if (new_pos == _position)
        return;
    const bool size_changed = new_pos.GetSize() != _position.GetSize();
    _position = new_pos;
    if (size_changed)
        UpdateCircleMask();
    AdjustTransformation();
    _hasChangedPosition = true;
    _hasChangedSize = true;
}

void Viewport::SetSize(const Size sz)
{
    // TODO: consider allowing size 0,0, in which case viewport is considered not visible
    Size fix_size = sz.IsNull() ? Size(1, 1) : sz;
    if (_position.GetWidth() == fix_size.Width && _position.GetHeight() == fix_size.Height)
        return;
    _position = RectWH(_position.Left, _position.Top, fix_size.Width, fix_size.Height);
    UpdateCircleMask();
    AdjustTransformation();
    _hasChangedSize = true;
}

void Viewport::SetAt(int x, int y)
{
    if (_position.Left == x && _position.Top == y)
        return;
    _position.MoveTo(Point(x, y));
    AdjustTransformation();
    _hasChangedPosition = true;
}

void Viewport::SetVisible(bool on)
{
    _visible = on;
    _hasChangedVisible = true;
}

void Viewport::SetZOrder(int zorder)
{
    _zorder = zorder;
    _hasChangedVisible = true;
}

void Viewport::SetShape(ViewportShape shape)
{
    if (_shape == shape)
        return;

    _shape = shape;
    UpdateCircleMask();
    _hasChangedVisible = true;
}

void Viewport::SetMaskSprite(int sprite)
{
    if (_maskSprite == sprite)
        return;

    _maskSprite = sprite;
    _hasChangedVisible = true;
}

int Viewport::GetActiveMaskSprite() const
{
    int sprite = -1;

    if (_shape == kViewportShapeCircle)
        sprite = _circleMaskSprite;
    else if (_shape == kViewportShapeSprite)
        sprite = _maskSprite;

    return spriteset.DoesSpriteExist(sprite) ? sprite : -1;
}

void Viewport::RestoreMaskState(ViewportShape shape, int mask_sprite, int circle_sprite)
{
    _shape = shape;
    _maskSprite = mask_sprite;
    _circleMaskSprite = circle_sprite;
    _hasChangedVisible = true;
}

void Viewport::FreeCircleMask()
{
    if (_circleMaskSprite > 0)
        free_dynamic_sprite(_circleMaskSprite, false);

    _circleMaskSprite = -1;
}

void Viewport::UpdateCircleMask()
{
    FreeCircleMask();

    if (_shape != kViewportShapeCircle)
        return;

    const Size sz = _position.GetSize();
    if (sz.IsNull())
        return;

    std::unique_ptr<Bitmap> mask(
        BitmapHelper::CreateClearBitmap(sz.Width, sz.Height, 32, 0));

    if (!mask)
        return;

    const double radius = std::min(sz.Width, sz.Height) / 2.0;
    const double cx = (sz.Width - 1) / 2.0;
    const double cy = (sz.Height - 1) / 2.0;

    for (int y = 0; y < sz.Height; ++y)
    {
        const double dy = y - cy;
        const double span_sq = radius * radius - dy * dy;

        if (span_sq < 0.0)
            continue;

        const double span = std::sqrt(span_sq);
        const int x1 = static_cast<int>(std::ceil(cx - span));
        const int x2 = static_cast<int>(std::floor(cx + span));

        if (x1 <= x2)
        {
            uint32_t* row =
                reinterpret_cast<uint32_t*>(mask->GetScanLineForWriting(y));

            std::fill(row + x1, row + x2 + 1, 0xFFFFFFFFu);
        }
    }

    _circleMaskSprite = add_dynamic_sprite(
        std::move(mask), SPF_OBJECTOWNED);
}

void Viewport::AdjustTransformation()
{
    auto locked_cam = _camera.lock();
    if (locked_cam)
    {
        auto cam_rc = locked_cam->GetRect();
        float scale_x = (float)_position.GetWidth() / (float)cam_rc.GetWidth();
        float scale_y = (float)_position.GetHeight() / (float)cam_rc.GetHeight();
        float rotate = locked_cam->GetRotation();
        Pointf pivot = locked_cam->GetEffectivePivot();

        glm::mat4 mat_v2c = glmex::make_transform2d(cam_rc.Left, cam_rc.Top,
            1.f / scale_x, 1.f / scale_y, Math::DegreesToRadians(rotate),
            -cam_rc.GetWidth() * pivot.X, -cam_rc.GetHeight() * pivot.Y
            );
        _v2cTransform = glmex::translate(mat_v2c, -_position.Left, -_position.Top);

        glm::mat4 mat_c2v = glmex::translate(_position.Left, _position.Top);
        _c2vTransform = glmex::inv_transform2d(mat_c2v, -cam_rc.Left, -cam_rc.Top,
            scale_x, scale_y, -Math::DegreesToRadians(rotate),
            cam_rc.GetWidth() * pivot.X, cam_rc.GetHeight() * pivot.Y
            );
    }
}

PCamera Viewport::GetCamera() const
{
    return _camera.lock();
}

void Viewport::LinkCamera(PCamera cam)
{
    _camera = cam;
    AdjustTransformation();
}

VpPoint Viewport::RoomToScreen(int roomx, int roomy, bool clip) const
{
    auto cam = _camera.lock();
    if (!cam)
        return std::make_pair(Point(), -1);
    glm::vec4 v = _c2vTransform * glmex::vec4(roomx, roomy);
    Point screen_pt(v.x, v.y);
    if (clip && !ContainsPoint(screen_pt))
        return std::make_pair(Point(), -1);
    return std::make_pair(screen_pt, _id);
}

bool Viewport::ContainsPoint(const Point& pt) const
{
    if (!_position.IsInside(pt))
        return false;

    if (_shape == kViewportShapeRectangle)
        return true;

    const int sprite = GetActiveMaskSprite();
    if (sprite < 0)
        return false;

    const Bitmap* mask = spriteset[sprite];
    if (!mask)
        return false;

    const int64_t local_x = pt.X - _position.Left;
    const int64_t local_y = pt.Y - _position.Top;

    const int mask_x = static_cast<int>(
        (local_x * 2 + 1) * mask->GetWidth() / (2LL * _position.GetWidth()));
    const int mask_y = static_cast<int>(
        (local_y * 2 + 1) * mask->GetHeight() / (2LL * _position.GetHeight()));

    const int pixel = mask->GetPixel(mask_x, mask_y);

    if (mask->GetColorDepth() == 32)
        return geta32(pixel) != 0;

    return pixel != mask->GetMaskColor();
}

VpPoint Viewport::ScreenToRoom(int scrx, int scry, bool clip) const
{
    Point screen_pt(scrx, scry);
    if (clip && !ContainsPoint(screen_pt))
        return std::make_pair(Point(), -1);
    auto cam = _camera.lock();
    if (!cam)
        return std::make_pair(Point(), -1);

    glm::vec4 v = _v2cTransform * glmex::vec4(scrx, scry);
    Point p(v.x, v.y);
    return std::make_pair(p, _id);
}
