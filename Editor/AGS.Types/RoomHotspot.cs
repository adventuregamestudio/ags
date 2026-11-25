using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Drawing;
using System.Text;
using System.Xml;

namespace AGS.Types
{
    [PropertyTab(typeof(PropertyTabEvents), PropertyTabScope.Component)]
    [DefaultProperty("DisplayName")]
    public class RoomHotspot : IHasID, IChangeNotification, IToXml
    {
		public const string PROPERTY_NAME_SCRIPTNAME = "ScriptName";
        public const string PROPERTY_NAME_DISPLAYNAME = "DisplayName";

        private int _id;
        private string _scriptName = string.Empty;
        private string _displayName = string.Empty;
        private Point _walkToPoint;
        private CustomProperties _properties = new CustomProperties(CustomPropertyAppliesTo.Hotspots);
        // Game Events
        private Interactions _interactions = new Interactions(InteractionSchema.Instance);
        private string _onAnyClick = string.Empty;
        private string _onWalkOn = string.Empty;
        private string _onMouseMove = string.Empty;
        //
        private Room _room;

		public RoomHotspot(Room room)
		{
			_room = room;
		}

        [AGSNoSerialize()]
        [Browsable(false)]
        public Room Room
        {
            get { return _room; }
        }

        [AGSNoSerialize]
        [Description("The ID number of the hotspot")]
        [Category("Design")]
        [ReadOnly(true)]
        [BrowsableMultiedit(false)]
        public int ID
        {
            get { return _id; }
            set { _id = value; }
        }

        [DisplayName(PROPERTY_NAME_DISPLAYNAME)]
        [Description("Description of the hotspot")]
        [Category("Appearance")]
        [EditorAttribute(typeof(MultiLineStringUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string DisplayName
        {
            get { return _displayName; }
            set { _displayName = value; }
        }

        [Obsolete]
        [Browsable(false)]
        public string Description
        {
            get { return DisplayName; }
            set { DisplayName = value; }
        }

        [DisplayName(PROPERTY_NAME_SCRIPTNAME)]
		[Description("The script name of the hotspot")]
        [Category("Design")]
        [BrowsableMultiedit(false)]
        public string ScriptName
        {
            get { return _scriptName; }
            set { _scriptName = Utilities.ValidateScriptName(value); }
        }

        [Obsolete]
        [Browsable(false)]
        public string Name
        {
            get { return ScriptName; }
            set { ScriptName = value; }
        }

        [Description("Optional position, may be used in script to walk player character when the hotspot is interacted with")]
        [Category("Design")]
        public Point WalkToPoint
        {
            get { return _walkToPoint; }
            set { _walkToPoint = value; }
        }

        [Browsable(false)]
        public string PropertyGridTitle
        {
            get { return TypesHelper.MakePropertyGridTitle("Hotspot", _scriptName, _displayName, _id); }
        }

        [AGSSerializeClass()]
        [Description("Custom properties for this hotspot")]
        [AutoExpand]
        public CustomProperties Properties
        {
            get { return _properties; }
            protected set
            {
                _properties = value;
                _properties.AppliesTo = CustomPropertyAppliesTo.Hotspots;
            }
        }

        #region Game Events

        [AGSSerializeClass()]
        [Browsable(false)]
        [Category("Cursor Events")]
        [ScriptFunction("Hotspot *theHotspot, CursorMode mode")]
        public Interactions Interactions
        {
            get { return _interactions; }
        }

        [DisplayName("Any click on")]
        [Category("Cursor Events")]
        [Browsable(false)]
        [AGSEventsTabProperty(), AGSEventProperty()]
        [ScriptFunction("AnyClick", "Hotspot *theHotspot, CursorMode mode")]
        [EditorAttribute(typeof(ScriptFunctionUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string OnAnyClick
        {
            get { return _onAnyClick; }
            set { _onAnyClick = value; }
        }

        [DisplayName("Player stands on hotspot")]
        [Category("Events")]
        [Browsable(false)]
        [AGSEventsTabProperty(), AGSEventProperty()]
        [ScriptFunction("WalkOn", "Hotspot *theHotspot")]
        [EditorAttribute(typeof(ScriptFunctionUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string OnWalkOn
        {
            get { return _onWalkOn; }
            set { _onWalkOn = value; }
        }

        [DisplayName("Mouse moves over hotspot")]
        [Category("Events")]
        [Browsable(false)]
        [AGSEventsTabProperty(), AGSEventProperty()]
        [ScriptFunction("MouseMove", "Hotspot *theHotspot")]
        [EditorAttribute(typeof(ScriptFunctionUIEditor), typeof(System.Drawing.Design.UITypeEditor))]
        public string OnMouseMove
        {
            get { return _onMouseMove; }
            set { _onMouseMove = value; }
        }

        #endregion // Game Events

        void IChangeNotification.ItemModified()
		{
			(_room as IChangeNotification).ItemModified();
		}

        #region Serialization

        public RoomHotspot(Room room, XmlNode node) : this(room)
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
            interactions.FromXml(node);
            // Convert old interaction events to our new event properties
            if (interactions.IndexedFunctionNames.Count > 0)
            {
                OnWalkOn = interactions.IndexedFunctionNames.TryGetValueOrDefault(0, string.Empty);
                OnAnyClick = interactions.IndexedFunctionNames.TryGetValueOrDefault(5, string.Empty);
                OnMouseMove = interactions.IndexedFunctionNames.TryGetValueOrDefault(6, string.Empty);
                interactions.RemapLegacyFunctionIndexes(new int[]
                {
                -1 /* Walk */, 1 /* Look */, 2 /* Interact */, 4 /* Talk */, 3 /* UseInv */,
                7 /* PickUp */, -1 /* Pointer */, -1 /* Wait */, 8 /* Mode8 */, 9 /* Mode9 */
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
    }
}
