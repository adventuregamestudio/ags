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
// Definition for the game viewports and cameras.
//
//=============================================================================
#ifndef __AGS_EE_AC__VIEWPORT_H
#define __AGS_EE_AC__VIEWPORT_H

#include <memory>
#include <vector>
#include "util/geometry.h"
#include "util/scaling.h"
#include "util/matrix.h"

enum ViewportShape
{
    kViewportShapeRectangle = 0,
    kViewportShapeCircle = 1,
    kViewportShapeSprite = 2
};

class Camera;
class Viewport;

typedef std::shared_ptr<Camera> PCamera;
typedef std::shared_ptr<Viewport> PViewport;
typedef std::weak_ptr<Camera> CameraRef;
typedef std::weak_ptr<Viewport> ViewportRef;

// TODO: move to utility header
// From https://stackoverflow.com/questions/45507041/how-to-check-if-weak-ptr-is-empty-non-assigned
// Tests that weak_ptr is empty (was not initialized with valid reference)
template <typename T>
bool is_uninitialized(std::weak_ptr<T> const& weak) {
    using wt = std::weak_ptr<T>;
    return !weak.owner_before(wt{}) && !wt{}.owner_before(weak);
}


// Camera defines a "looking eye" inside the room, its position and size.
// It does not render anywhere on its own, instead it is linked to a viewport
// and latter draws what that camera sees.
// One camera may be linked to multiple viewports.
// Camera does not move on its own, this is performed by separate behavior
// algorithm. But it provides "lock" property that tells if its position is
// currently owned by user script.
// Camera's position may be optionally restricted to the room's background;
// currently this is done only in backwards-compatible mode (when running games
// made prior to 4.0.0.35). However, this may be made a settable script property.
// IMPORTANT: while auto-following a player character camera is ALWAYS clamped
// to the room's background.
class Camera
{
public:
    // Gets camera ID (serves as an index)
    inline int GetID() const { return _id; }
    // Sets new camera ID
    void SetID(int id);
    // Returns Room camera position and size inside the room (in room coordinates)
    const Rect &GetRect() const;
    // Sets whether camera must restrict its position to the room's background
    void SetRestrictToRoom(bool restrict);
    // Sets explicit room camera's orthographic size
    void SetSize(const Size sz);
    // Puts room camera to the new location in the room
    void SetAt(int x, int y);
    // Returns camera's rotation, in degrees
    float GetRotation() const;
    // Sets camera's rotation, in degrees
    void SetRotation(float degrees);
    Pointf GetPivot() const;
    void SetPivot(const Pointf &pivot);
    Point GetPivotOffset() const;
    void SetPivotOffset(const Point &pivot_off);
    Pointf GetEffectivePivot() const;
    int GetShaderID() const { return _shaderID; }
    int GetShaderHandle() const { return _shaderHandle; }
    void SetShader(int shader_id, int shader_handle) { _shaderID = shader_id; _shaderHandle = shader_handle; }

    // Tells if camera is currently locked at custom position
    bool IsLocked() const;
    // Tells if camera is restricted to the room background by size and position
    bool IsRestrictedToRoom() const;
    // Tells if camera's position should be clamped to a room background:
    // this happens when camera is either explicitly restricted to the room, or following player character.
    inline bool ShouldClampToRoom() { return IsRestrictedToRoom() || !IsLocked(); }
    // Locks room camera at its current position
    void Lock();
    // Similar to SetAt, but also locks camera preventing it from following player character
    void LockAt(int x, int y);
    // Releases camera lock, letting it follow player character
    void Release();

    // Link this camera to a new viewport; this does not unlink any linked ones
    void LinkToViewport(ViewportRef viewport);
    // Unlinks this camera from a given viewport; does nothing if link did not exist
    void UnlinkFromViewport(int id);
    // Get the array of linked viewport references
    const std::vector<ViewportRef> &GetLinkedViewports() const;

    // Tell if this camera has changed recently
    inline bool HasChangedPosition() const { return _hasChangedPosition; }
    inline bool HasChangedSize() const { return _hasChangedSize; }
    // Clears the changed flags
    void ClearChangedFlags()
    {
        _hasChangedPosition = false;
        _hasChangedSize = false;
    }

private:
    void AdjustTransformations();

    int _id = -1;
    // Actual position and orthographic size
    Rect _position;
    // Rotation in degrees
    float _rotation = 0.0;
    Pointf _pivot = Pointf(.5f, .5f); // default: center
    Point _pivotOff;
    // TODO: a RAII wrapper over managed handle, that auto releases the reference
    int _shaderID = 0;
    int _shaderHandle = 0;
    // Locked or following player automatically
    bool _locked = false;
    // Position restricted to the room background
    bool _isRestrictToRoom = false;
    // Linked viewport refs, used to notify viewports of camera changes
    std::vector<ViewportRef> _viewportRefs;
    // Flags that tell whether this camera's position on screen has changed recently
    bool _hasChangedPosition = false;
    bool _hasChangedSize = false;
};


// A result of coordinate conversion between screen and the room,
// tells which viewport was used to pass the "touch" through.
typedef std::pair<Point, int> VpPoint;


// Viewport class defines a rectangular area on game screen where the contents
// of a Camera are rendered.
// Viewport may have one linked camera at a time.
class Viewport
{
public:
    // Gets viewport ID (serves as an index)
    inline int GetID() const { return _id; }
    // Sets new viewport ID
    void SetID(int id);
    // Returns viewport's position on screen
    inline const Rect &GetRect() const { return _position; }
    // Returns viewport's room-to-screen (camera -> viewport) transformation
    inline const glm::mat4 &GetR2STransform() const { return _c2vTransform; }
    // Returns viewport's screen-to-room (viewport -> camera) transformation
    inline const glm::mat4 &GetS2RTransform() const { return _v2cTransform; }
    // Set viewport's rectangle on screen
    void SetRect(const Rect &rc);
    // Sets viewport size
    void SetSize(const Size sz);
    // Sets viewport's position on screen
    void SetAt(int x, int y);

    // Tells whether viewport content is rendered on screen
    bool IsVisible() const { return _visible; }
    // Changes viewport visibility
    void SetVisible(bool on);
    // Gets the order viewport is displayed on screen
    int GetZOrder() const { return _zorder; }
    // Sets the viewport's z-order on screen
    void SetZOrder(int zorder);

    ViewportShape GetShape() const { return _shape; }
    void SetShape(ViewportShape shape);

    int GetMaskSprite() const { return _maskSprite; }
    void SetMaskSprite(int sprite);
    int GetActiveMaskSprite() const;
    int GetCircleMaskSprite() const { return _circleMaskSprite; }
    void RestoreMaskState(ViewportShape shape, int mask_sprite, int circle_sprite);
    void FreeCircleMask();
    bool ContainsPoint(const Point& pt) const;

    int GetShaderID() const { return _shaderID; }
    int GetShaderHandle() const { return _shaderHandle; }
    void SetShader(int shader_id, int shader_handle) { _shaderID = shader_id; _shaderHandle = shader_handle; }

    // Calculates room-to-viewport coordinate conversion.
    void AdjustTransformation();
    // Returns linked camera
    PCamera GetCamera() const;
    // Links new camera to this viewport, overriding existing link;
    // pass nullptr to leave viewport without a camera link
    void LinkCamera(PCamera cam);

    // Converts room coordinates to the game screen coordinates through this viewport;
    // if clipping is on, the function will fail for room coordinates outside of camera
    VpPoint RoomToScreen(int roomx, int roomy, bool clip = false) const;
    // Converts game screen coordinates to the room coordinates through this viewport;
    // if clipping is on, the function will fail for screen coordinates outside of viewport
    VpPoint ScreenToRoom(int scrx, int scry, bool clip = false) const;

    // Following functions tell if this viewport has changed recently
    inline bool HasChangedPosition() const { return _hasChangedPosition; }
    inline bool HasChangedSize() const { return _hasChangedSize; }
    inline bool HasChangedVisible() const { return _hasChangedVisible; }
    inline void SetChangedVisible() { _hasChangedVisible = true; }
    // Clears the changed flags
    inline void ClearChangedFlags()
    {
        _hasChangedPosition = false;
        _hasChangedSize = false;
        _hasChangedVisible = false;
    }

private:
    int _id = -1;
    // Position of the viewport on screen
    Rect _position;
    // Linked camera reference
    CameraRef _camera;
    // Coordinate tranform camera -> viewport
    glm::mat4 _c2vTransform;
    // Coordinate tranform viewport -> camera
    glm::mat4 _v2cTransform;
    bool _visible = true;
    int _zorder = 0;
    ViewportShape _shape = kViewportShapeRectangle;
    int _maskSprite = 0;
    int _circleMaskSprite = -1;

    void UpdateCircleMask();
    // TODO: a RAII wrapper over managed handle, that auto releases the reference
    int _shaderID = 0;
    int _shaderHandle = 0;
    // Flags that tell whether this viewport's position on screen has changed recently
    bool _hasChangedPosition = false;
    bool _hasChangedOffscreen = false;
    bool _hasChangedSize = false;
    bool _hasChangedVisible = false;
};

#endif // __AGS_EE_AC__VIEWPORT_H
