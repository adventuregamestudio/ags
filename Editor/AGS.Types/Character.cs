using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Text;
using System.Xml;
using System.Drawing;

namespace AGS.Types
{
    [Serializable]
    [PropertyTab(typeof(PropertyTabEvents), PropertyTabScope.Component)]
    [DefaultProperty("StartingRoom")]
    public class Character : IHasID, ICustomTypeDescriptor, IToXml, IComparable<Character>, ICloneable
    {
        public const string PROPERTY_NAME_SCRIPTNAME = "ScriptName";
        public const string PROPERTY_NAME_DISPLAYNAME = "DisplayName";
        public const string PROPERTY_NAME_STARTINGROOM = "StartingRoom";
        public const int NARRATOR_CHARACTER_ID = 999;

        private int _id;
        private string _scriptName = string.Empty;
        private string _displayName = string.Empty;
        private int _view = 1;
        private int _speechView;
        private int _idleView;
        private int _idleDelay = 20;
        private int _idleAnimationDelay = 4;
        private int _thinkingView;
        private int _blinkingView;
        private int _opacity = 255;
        private GraphicAnchor _graphicAnchor = new GraphicAnchor(FrameAlignment.BottomCenter);
        private Point _graphicOffset = new Point();
        private int _startingRoom = -1;
        private int _startX = 160, _startY = 120;
        private int _baseline = 0;
        private bool _uniformMovementSpeed = true;
        private int _movementSpeed = 3;
        private int _movementSpeedX, _movementSpeedY;
        private int _animationDelay = 4;
        private int _speechAnimationDelay = 5;
        private int _speechColor = 12;
        private bool _enabled = true;
        private bool _visible = true;
        private bool _solid = true;
        private Rectangle _blockingRect = Rectangle.Empty;
        private bool _clickable = true;
        private bool _useRoomAreaScaling = true;
        private bool _useRoomAreaLighting = true;
        private bool _turnBeforeWalking = true;
        private bool _turnWhenFacing = true;
        private bool _diagonalLoops = true;
        private bool _adjustSpeedWithScaling;
        private bool _adjustVolumeWithScaling;
        private bool _movementLinkedToAnimation = false;
        private CustomProperties _properties = new CustomProperties(CustomPropertyAppliesTo.Characters);
        // Game Events
        private string _scriptModule = Script.GLOBAL_SCRIPT_FILE_NAME;
        private Interactions _interactions = new Interactions(InteractionSchema.Instance);
        private string _onAnyClick = string.Empty;
        private string _onFrameEvent = string.Empty;

        public Character()
        {
        }

        public Character(int id, string scriptName)
        {
            _id = id;
            _scriptName = scriptName;
        }

        [Description("The ID number of the character")]
        [Category("Design")]
        [ReadOnly(true)]
        [BrowsableMultiedit(false)]
        public int ID
        {
            get { return _id; }
            set { _id = value; }
        }

        [DisplayName(PROPERTY_NAME_SCRIPTNAME)]
        [Description("The script name of the character")]
        [Category("Design")]
        [BrowsableMultiedit(false)]
        public string ScriptName
        {
            get { return _scriptName; }
            set { _scriptName = Utilities.ValidateScriptName(value); }
        }

        [DisplayName(PROPERTY_NAME_DISPLAYNAME)]
        [Description("The full name of the character")]
        [Category("Design")]
        [EditorAttribute(typeof(MultiLineStringUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string DisplayName
        {
            get { return _displayName; }
            set { _displayName = value; }
        }

        [Obsolete]
        [Browsable(false)]
        public string RealName
        {
            get { return DisplayName; }
            set { DisplayName = value; }
        }

        [Description("The normal walking view for the character")]
        [Category("Appearance")]
        [EditorAttribute(typeof(ViewUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public int NormalView
        {
            get { return _view; }
            set { _view = Math.Max(0, value); }
        }

        [Description("The talking view for the character")]
        [Category("Appearance")]
        [EditorAttribute(typeof(ViewUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public int SpeechView
        {
            get { return _speechView; }
            set { _speechView = Math.Max(0, value); }
        }

        [Description("The idle view for the character")]
        [Category("Appearance")]
        [EditorAttribute(typeof(ViewUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public int IdleView
        {
            get { return _idleView; }
            set { _idleView = Math.Max(0, value); }
        }

        [Description("Delay before the idle view activates, in seconds. Setting this to 0 causes the idle view to be looped continuously when the character is not moving.")]
        [Category("Appearance")]
        [DefaultValue(20)]
        public int IdleDelay
        {
            get { return _idleDelay; }
            set { _idleDelay = Math.Max(0, value); }
        }

        [Description("Delay between changing frames whilst idle animation")]
        [Category("Appearance")]
        public int IdleAnimationDelay
        {
            get { return _idleAnimationDelay; }
            set { _idleAnimationDelay = value; }
        }

        [Description("The thinking view for the character")]
        [Category("Appearance")]
        [EditorAttribute(typeof(ViewUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public int ThinkingView
        {
            get { return _thinkingView; }
            set { _thinkingView = Math.Max(0, value); }
        }

        [Description("The blinking view for the character")]
        [Category("Appearance")]
        [EditorAttribute(typeof(ViewUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public int BlinkingView
        {
            get { return _blinkingView; }
            set { _blinkingView = Math.Max(0, value); }
        }

        [Description("The blend mode for the character")]
        [Category("Appearance")]
        [TypeConverter(typeof(EnumTypeConverter))]
        [DefaultValue(BlendMode.Normal)]
        public BlendMode BlendMode
        {
            get;
            set;
        }

        [Obsolete]
        [Browsable(false)]
        public int Transparency
        {
            get { return TypesHelper.Alpha255ToTrans100(Opacity); }
            set { Opacity = TypesHelper.Trans100ToAlpha255(value); }
        }

        [Description("This character's opacity (0-255)")]
        [Category("Appearance")]
        [DefaultValue(255)]
        public int Opacity
        {
            get { return _opacity; }
            set { _opacity = Math.Max(0, Math.Min(255, value)); }
        }

        [Description("This character's graphic anchor")]
        [Category("Appearance")]
        [DefaultValue(typeof(GraphicAnchor), "0.5, 1")]
        [TypeConverter(typeof(GraphicAnchorPropertyTypeConverter))]
        [AGSSerializeWithTypeConverter]
        public GraphicAnchor GraphicAnchor
        {
            get { return _graphicAnchor; }
            set { _graphicAnchor = value; }
        }

        [Description("This character's graphic offset")]
        [Category("Appearance")]
        [DefaultValue(typeof(Point), "0, 0")]
        public Point GraphicOffset
        {
            get { return _graphicOffset; }
            set { _graphicOffset = value; }
        }

        [Description("Room number that the character starts in")]
        [Category("Design")]
        [TypeConverter(typeof(RoomListTypeConverter))]
        public int StartingRoom
        {
            get { return _startingRoom; }
            set { _startingRoom = value; }
        }

        [Description("X co-ordinate within the room where the character starts")]
        [Category("Design")]
        public int StartX
        {
            get { return _startX; }
            set { _startX = value; }
        }

        [Description("Y co-ordinate within the room where the character starts")]
        [Category("Design")]
        public int StartY
        {
            get { return _startY; }
            set { _startY = value; }
        }

        [Description("The Y co-ordinate used to determine whether this character is in front of or behind other things. Set as 0 to use own character's Y position as a baseline.")]
        [Category("Design")]
        [DefaultValue(0)]
        [RefreshProperties(RefreshProperties.All)]
        public int Baseline
        {
            get { return _baseline; }
            set { _baseline = value; }
        }

        [AGSNoSerialize]
        [Description("Allows you to manually specify this character's position in the front-to-back z-order, rather than the default behaviour of using its Y co-ordinate.")]
        [Category("Design")]
        [DefaultValue(false)]
        [RefreshProperties(RefreshProperties.All)]
        public bool BaselineOverridden
        {
            get { return _baseline > 0; }
            set
            {
                if ((value) && (_baseline < 1))
                {
                    _baseline = 1;
                }
                if ((!value) && (_baseline > 0))
                {
                    _baseline = 0;
                }
            }
        }

        [Browsable(false)]
        public int EffectiveBaseline
        {
            get { return BaselineOverridden ? Baseline : StartY; }
        }

        [Description("Whether to move at the same speed for horizontal and vertical directions")]
        [Category("Movement")]
        [RefreshProperties(RefreshProperties.All)]
        public bool UniformMovementSpeed
        {
            get { return _uniformMovementSpeed; }
            set 
            { 
                _uniformMovementSpeed = value;
                if ((!_uniformMovementSpeed) && (_movementSpeedX == 0))
                {
                    _movementSpeedX = _movementSpeed;
                    _movementSpeedY = _movementSpeed;
                }
            }
        }

        [Description("The character's movement speed")]
        [Category("Movement")]
        public int MovementSpeed
        {
            get { return _movementSpeed; }
            set { _movementSpeed = value; }
        }

        [Description("X component of the movement speed")]
        [Category("Movement")]
        public int MovementSpeedX
        {
            get { return _movementSpeedX; }
            set { _movementSpeedX = value; }
        }

        [Description("Y component of the movement speed")]
        [Category("Movement")]
        public int MovementSpeedY
        {
            get { return _movementSpeedY; }
            set { _movementSpeedY = value; }
        }

        [Description("Delay between changing frames whilst animating or walking")]
        [Category("Movement")]
        public int AnimationDelay
        {
            get { return _animationDelay; }
            set { _animationDelay = value; }
        }

        [Description("Delay between changing frames whilst talking")]
        [Category("Appearance")]
        public int SpeechAnimationDelay
        {
            get { return _speechAnimationDelay; }
            set { _speechAnimationDelay = value; }
        }

        [Description("Color of character's speech text")]
        [Category("Appearance")]
        [Editor(typeof(ColorUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        [TypeConverter(typeof(CustomColorConverter))]
        [SerializeAsHex]
        public int SpeechColor
        {
            get { return _speechColor; }
            set { _speechColor = value; }
        }

        [Description("If true, this character cannot walk through any other characters marked as Solid")]
        [Category("Movement")]
        [DefaultValue(true)]
        public bool Solid
        {
            get { return _solid; }
            set { _solid = value; }
        }
        
        [Description("Defines a rectangle in relative coordinates around the character's position, which prevents other solid characters from walking through.")]
        [Category("Movement")]
        public Rectangle BlockingRectangle
        {
            get { return _blockingRect; }
            set { _blockingRect = value; }
        }

        private void ResetBlockingRectangle() => BlockingRectangle = Rectangle.Empty;
        private bool ShouldSerializeBlockingRectangle() => BlockingRectangle != Rectangle.Empty;

        [Description("If true, this character will be initially visible and updated during game update.")]
        [Category("Design")]
        public bool Enabled
        {
            get { return _enabled; }
            set { _enabled = value; }
        }

        [Description("If true, this character will be initially visible.")]
        [Category("Design")]
        public bool Visible
        {
            get { return _visible; }
            set { _visible = value; }
        }

        [Description("If true, this character can be clicked on; otherwise mouse clicks will pass through it")]
        [Category("Design")]
        [DefaultValue(true)]
        public bool Clickable
        {
            get { return _clickable; }
            set { _clickable = value; }
        }

        [Description("Whether the character should be affected by walkable area scaling")]
        [Category("Appearance")]
        [DefaultValue(true)]
        public bool UseRoomAreaScaling
        {
            get { return _useRoomAreaScaling; }
            set { _useRoomAreaScaling = value; }
        }

        [Description("Whether the character should be affected by walkable area lighting")]
        [Category("Appearance")]
        [DefaultValue(true)]
        public bool UseRoomAreaLighting
        {
            get { return _useRoomAreaLighting; }
            set { _useRoomAreaLighting = value; }
        }

        [Description("Whether the character will turn on the spot to face their new direction before walking")]
        [Category("Movement")]
        [DefaultValue(false)]
        public bool TurnBeforeWalking
        {
            get { return _turnBeforeWalking; }
            set { _turnBeforeWalking = value; }
        }

        [Description("Whether the character will turn on the spot to face the new standing direction")]
        [Category("Movement")]
        [DefaultValue(false)]
        public bool TurnWhenFacing
        {
            get { return _turnWhenFacing; }
            set { _turnWhenFacing = value; }
        }

        [Description("Specifies that the walking view is using loops 4-7 for diagonal directions")]
        [Category("Movement")]
        [DefaultValue(false)]
        public bool DiagonalLoops
        {
            get { return _diagonalLoops; }
            set { _diagonalLoops = value; }
        }

        [Description("Adjusts the character's movement speed in line with their scaling level")]
        [Category("Movement")]
        [DefaultValue(false)]
        public bool AdjustSpeedWithScaling
        {
            get { return _adjustSpeedWithScaling; }
            set { _adjustSpeedWithScaling = value; }
        }

        [Description("Adjusts the volume of any frame-linked sounds depending on the character's scaling level")]
        [Category("Appearance")]
        [DefaultValue(false)]
        public bool AdjustVolumeWithScaling
        {
            get { return _adjustVolumeWithScaling; }
            set { _adjustVolumeWithScaling = value; }
        }

        [Description("The character will only move when its animation frame changes (this avoids a 'gliding' effect)")]
        [Category("Movement")]
        [DefaultValue(false)]
        public bool MovementLinkedToAnimation
        {
            get { return _movementLinkedToAnimation; }
            set { _movementLinkedToAnimation = value; }
        }

        [Browsable(false)]
        public string WindowTitle
        {
            get { return "Char: " + this.ScriptName; }
        }

        [AGSSerializeClass()]
        [Description("Custom properties for this character")]
        [AutoExpand]
        public CustomProperties Properties
        {
            get { return _properties; }
            protected set 
            {
                _properties = value;
                _properties.AppliesTo = CustomPropertyAppliesTo.Characters;
            }
        }

        #region Game Events

        [Description("Script module which contains this character's event functions")]
        [Category("(Basic)")]
        [Browsable(false)]
        [AGSEventsTabProperty()]
        [TypeConverter(typeof(ScriptListTypeConverter))]
        public string ScriptModule
        {
            get { return _scriptModule; }
            set
            {
                _scriptModule = value;
                _interactions.ScriptModule = value;
            }
        }

        [AGSNoSerialize()]
        [Browsable(false)]
        [Category("Cursor Events")]
        [ScriptFunction("Character *theCharacter, CursorMode mode")]
        public Interactions Interactions
        {
            get { return _interactions; }
        }

        [DisplayName("Any click on")]
        [Category("Cursor Events")]
        [Browsable(false)]
        [AGSEventsTabProperty(), AGSEventProperty()]
        [ScriptFunction("AnyClick", "Character *theCharacter, CursorMode mode")]
        [EditorAttribute(typeof(ScriptFunctionUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string OnAnyClick
        {
            get { return _onAnyClick; }
            set { _onAnyClick = value; }
        }

        [Description("Script function to run when the animating character displays a frame with custom event")]
        [Category("Events")]
        [Browsable(false)]
        [AGSEventsTabProperty(), AGSEventProperty()]
        [ScriptFunction("OnFrameEvent", "Character *theCharacter, int view, int loop, int frame, String eventName")]
        [EditorAttribute(typeof(ScriptFunctionUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string OnFrameEvent
        {
            get { return _onFrameEvent; }
            set { _onFrameEvent = value; }
        }

        #endregion // Game Events

        [Browsable(false)]
        public string PropertyGridTitle
        {
            get { return TypesHelper.MakePropertyGridTitle("Character", _scriptName, _displayName, _id); }
        }

        #region Serialization

        public Character(XmlNode node)
        {
            SerializeUtils.DeserializeFromXML(this, node);
            LoadAndConvertInteractionEvents(node);
        }

        private void LoadAndConvertInteractionEvents(XmlNode node)
        {
            if (node.SelectSingleNode("Interactions") == null)
                return;

            // Load events into the temporary interactions object with no Schema first
            Interactions interactions = new Interactions(null);
            // Keep the script module read with the ScriptModule property; an old format
            // Interactions node may still override it with its own
            interactions.ScriptModule = _interactions.ScriptModule;
            interactions.FromXml(node);
            // Convert old interaction events to our new event properties
            if (interactions.IndexedFunctionNames.Count > 0)
            {
                OnAnyClick = interactions.IndexedFunctionNames.TryGetValueOrDefault(4, string.Empty);
                interactions.RemapLegacyFunctionIndexes(new int[]
                {
                -1 /* Walk */, 0 /* Look */, 1 /* Interact */, 2 /* Talk */, 3 /* UseInv */,
                5 /* PickUp */, -1 /* Pointer */, -1 /* Wait */, 6 /* Mode8 */, 7 /* Mode9 */
                });
            }

            // Save converted interactions, and assign global schema
            _interactions = interactions;
            _interactions.Schema = InteractionSchema.Instance;
        }

        public void ToXml(XmlTextWriter writer)
        {
            SerializeUtils.SerializeToXML(this, writer, false);
            _interactions.ToXml(writer);
            writer.WriteEndElement();
        }

        #endregion // Serialization

        #region ICustomTypeDescriptor Members

        public AttributeCollection GetAttributes()
        {
            return TypeDescriptor.GetAttributes(this, true);
        }

        public string GetClassName()
        {
            return TypeDescriptor.GetClassName(this, true);
        }

        public string GetComponentName()
        {
            return TypeDescriptor.GetComponentName(this, true);
        }

        public TypeConverter GetConverter()
        {
            return TypeDescriptor.GetConverter(this, true);
        }

        public EventDescriptor GetDefaultEvent()
        {
            return TypeDescriptor.GetDefaultEvent(this, true);
        }

        public PropertyDescriptor GetDefaultProperty()
        {
            return TypeDescriptor.GetDefaultProperty(this, true);
        }

        public object GetEditor(Type editorBaseType)
        {
            return TypeDescriptor.GetEditor(this, editorBaseType, true);
        }

        public EventDescriptorCollection GetEvents(Attribute[] attributes)
        {
            return TypeDescriptor.GetEvents(this, attributes, true);
        }

        public EventDescriptorCollection GetEvents()
        {
            return TypeDescriptor.GetEvents(this, true);
        }

        public PropertyDescriptorCollection GetProperties(Attribute[] attributes)
        {
            // We want to hide the X & Y movement speed properties if they aren't
            // using Uniform Movement, and hide the standard movement speed property
            // if they are.
            PropertyDescriptorCollection properties = TypeDescriptor.GetProperties(this, attributes, true);
            List<PropertyDescriptor> wantProperties = new List<PropertyDescriptor>();
            foreach (PropertyDescriptor property in properties)
            {
                bool wantThisProperty = true;
                if ((_uniformMovementSpeed) &&
                    ((property.Name == "MovementSpeedX") || (property.Name == "MovementSpeedY")))
                {
                    wantThisProperty = false;
                }
                else if ((!_uniformMovementSpeed) && (property.Name == "MovementSpeed"))
                {
                    wantThisProperty = false;
                }
                else if ((!BaselineOverridden) && (property.Name == "Baseline"))
                {
                    wantThisProperty = false;
                }

                if (wantThisProperty)
                {
                    wantProperties.Add(property);
                }
            }
            return new PropertyDescriptorCollection(wantProperties.ToArray());
        }

        public PropertyDescriptorCollection GetProperties()
        {
            PropertyDescriptorCollection properties = TypeDescriptor.GetProperties(this, true);
            return properties;
        }

        public object GetPropertyOwner(PropertyDescriptor pd)
        {
            return this;
        }

        #endregion

        #region IComparable<Character> Members

        public int CompareTo(Character other)
        {
            return ID.CompareTo(other.ID);
        }

        #endregion

        #region IClonable Members

        public object Clone()
        {
            Character copy = this.MemberwiseClone() as Character;
            copy._interactions = this._interactions.Clone() as Interactions;
            copy._properties = this._properties.Clone() as CustomProperties;
            return copy;
        }

        #endregion
    }
}
