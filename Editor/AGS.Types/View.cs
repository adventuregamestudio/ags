using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Text;
using System.Xml;

namespace AGS.Types
{
    [Serializable]
    [DefaultProperty("ScriptName")]
    public class View : IHasID, IToXml, IComparable<View>, ICloneable
    {
        public delegate void ViewUpdatedHandler(View view);
        public event ViewUpdatedHandler ViewUpdated;

        private string _scriptName;
        private int _id;
        private List<ViewLoop> _loops = new List<ViewLoop>();

        public View()
        {
        }

        [Description("The ID number of the view")]
        [Category("Design")]
        [ReadOnly(true)]
        [BrowsableMultiedit(false)]
        public int ID
        {
            get { return _id; }
            set { _id = value; }
        }

        [Description("The script name of the view")]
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

        [Browsable(false)]
        [AGSNoSerialize()]
        public List<ViewLoop> Loops
        {
            get { return _loops; }
        }

        [Browsable(false)]
        [AGSNoSerialize()]
        public string WindowTitle
        {
            get { return "View: " + ScriptName; }
        }

        // TODO: remove this; should not be a part of the basic type,
        // but rather a part of the UI component
        [Browsable(false)]
        [AGSNoSerialize()]
        public string NameAndID
        {
            get { return _id.ToString() + ": " + _scriptName; }
        }

        /// <summary>
        /// Causes the ViewUpdated event to be fired. You should call this
        /// if you modify the view and need any currently open editor View
        /// windows to update to reflect the changes.
        /// </summary>
        public void NotifyClientsOfUpdate()
        {
            if (ViewUpdated != null)
            {
                ViewUpdated(this);
            }
        }

        public ViewLoop AddNewLoop()
        {
            ViewLoop newLoop = new ViewLoop();
            newLoop.ID = _loops.Count;
            _loops.Add(newLoop);
            return newLoop;
        }

        public View(XmlNode node)
        {
            _id = Convert.ToInt32(SerializeUtils.GetElementString(node, "ID"));
            // old-style script name (will get overridden by new one)
            _scriptName = SerializeUtils.GetElementStringOrDefault(node, "Name", _scriptName);
            _scriptName = SerializeUtils.GetElementStringOrDefault(node, "ScriptName", _scriptName);
            foreach (XmlNode loopNode in SerializeUtils.GetChildNodes(node, "Loops"))
            {
                _loops.Add(new ViewLoop(loopNode));
            }
        }

        public void ToXml(XmlTextWriter writer)
        {
            writer.WriteStartElement("View");
            writer.WriteElementString("ID", ID.ToString());
            writer.WriteElementString("ScriptName", _scriptName);

            writer.WriteStartElement("Loops");
            foreach (ViewLoop loop in _loops)
            {
                loop.ToXml(writer);
            }
            writer.WriteEndElement();

            writer.WriteEndElement();
        }

        #region IComparable<View> Members

        public int CompareTo(View other)
        {
            return ID.CompareTo(other.ID);
        }

        #endregion

        #region IClonable Members

        public object Clone()
        {
            View copy = this.MemberwiseClone() as View;
            copy._loops = new List<ViewLoop>();
            foreach (var loop in _loops)
                copy._loops.Add(loop.Clone());
            return copy;
        }

        #endregion
    }
}
