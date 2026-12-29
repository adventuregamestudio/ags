using System.Drawing;

namespace AGS.Editor
{
    /// <summary>
    /// Describes a sprite for the shared room editor drawing pass.
    /// </summary>
    public class RoomEditorSprite
    {
        public int SpriteNumber { get; }

        /// <summary>
        /// The sprite's bounding rectangle in room coordinates.
        /// </summary>
        public Rectangle Bounds { get; }

        public int Baseline { get; }
        public int DrawIndex { get; }

        /// <summary>
        /// Creates a room sprite description with its bounds and drawing order.
        /// </summary>
        public RoomEditorSprite(int spriteNumber, Rectangle bounds,
            int baseline, int drawIndex)
        {
            SpriteNumber = spriteNumber;
            Bounds = bounds;
            Baseline = baseline;
            DrawIndex = drawIndex;
        }
    }
}
