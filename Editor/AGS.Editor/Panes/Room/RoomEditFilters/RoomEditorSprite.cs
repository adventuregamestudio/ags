using System.Drawing;

namespace AGS.Editor
{
    public class RoomEditorSprite
    {
        public int SpriteNumber { get; }
        public Rectangle Bounds { get; }
        public int Baseline { get; }
        public int DrawIndex { get; }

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
