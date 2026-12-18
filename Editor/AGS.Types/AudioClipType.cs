using System;
using System.Collections.Generic;
using System.ComponentModel;
using System.Xml;

namespace AGS.Types
{
    [DefaultProperty("VolumeReductionWhileSpeechPlaying")]
    public class AudioClipType : IHasID, ICustomTypeDescriptor, IComparable<AudioClipType>
    {
        // Audio Type ID 0 is reserved for speech
        public const int FIRST_VALID_ID = 1;

        private bool _reserveExclusiveChannels = false;
        private int _reservedChannels = 0;
        private int _maxChannels = 0;

        [AGSNoSerialize]
        [Browsable(false)]
        public int ID { get { return TypeID; } set { TypeID = value; } }

        [ReadOnly(true)]
        [Description("The internal ID number of this audio type")]
        [Category("Design")]
        public int TypeID { get; set; }

        [Description("The name of this audio type")]
        [Category("Design")]
        [RefreshProperties(RefreshProperties.All)]
        [BrowsableMultiedit(false)]
        public string Name { get; set; }

        [DisplayName("MaxPlaybacks")]
        [Description("The maximum number of clips of this type that can play at the same time (0=unlimited)")]
        [Category("Design")]
        public int MaxChannels
        {
            get { return _maxChannels; }
            set
            {
                if (value < 0)
                    throw new ArgumentException("MaxPlaybacks cannot be negative");
                // For now we keep Reserved/Max values mutually exclusive, because only
                // single property is visible to user in property grid at the time.
                _maxChannels = value;
                _reservedChannels = 0;
            }
        }

        [Description("The number of audio channels reserved exclusively for this type")]
        [Category("Design")]
        public int ReservedChannels
        {
            get { return _reservedChannels; }
            set
            {
                if (value < 0)
                    throw new ArgumentException("ReservedChannels cannot be negative");
                // For now we keep Reserved/Max values mutually exclusive, because only
                // single property is visible to user in property grid at the time.
                _reservedChannels = value;
                _maxChannels = _reservedChannels;
            }
        }

        [Description("Whether this audio type reserves a number of channels exclusively for itself, or limits max simultaneous playbacks.")]
        [Category("Design")]
        [RefreshProperties(RefreshProperties.All)]
        public bool ReserveExclusiveChannels
        {
            get { return _reserveExclusiveChannels; }
            set
            {
                _reserveExclusiveChannels = value;
                if (_reserveExclusiveChannels)
                    _maxChannels = _reservedChannels;
                else
                    _reservedChannels = 0;
            }
        }

        [DisplayName("SpeechVolumeFactor")]
        [Description("Percentage factor to apply to the volume of clips of this type by while speech is playing")]
        [Category("Design")]
        public int VolumeReductionWhileSpeechPlaying { get; set; }

        [DisplayName("Crossfade tracks")]
        [Description("When all channels are full, the new track will crossfade over the one it is replacing")]
        [DefaultValue(CrossfadeSpeed.No)]
        [Category("Design")]
        public CrossfadeSpeed CrossfadeClips { get; set; }

        [Browsable(false)]
        public bool BackwardsCompatibilityType { get; set; }

        [AGSNoSerialize]
        [Description("The name by which the script will know this audio type")]
        [Category("Design")]
        [BrowsableMultiedit(false)]
        public string ScriptID
        {
            get
            {
                if (Name.Length < 1)
                {
                    return string.Empty;
                }
                string scriptName = "eAudioType" + Name;
                for (int i = 0; i < scriptName.Length; i++)
                {
                    if (!scriptName[i].IsScriptWordChar())
                    {
                        scriptName = scriptName.Replace(scriptName[i].ToString(), string.Empty);
                    }
                }
                return scriptName;
            }
        }

        public AudioClipType(int typeID, string name)
        {
            TypeID = typeID;
            Name = name;
        }

        public AudioClipType(int typeID, string name, int maxChannels, int volumeReductionWhileSpeechPlaying, bool backwardsCompatType, CrossfadeSpeed crossfading)
        {
            this.TypeID = typeID;
            this.Name = name;
            this.MaxChannels = maxChannels;
            this.VolumeReductionWhileSpeechPlaying = volumeReductionWhileSpeechPlaying;
            this.BackwardsCompatibilityType = backwardsCompatType;
            this.CrossfadeClips = crossfading;
        }

        public AudioClipType(XmlNode node)
        {
            SerializeUtils.DeserializeFromXML(this, node);
        }

        public void ToXml(XmlTextWriter writer)
        {
            SerializeUtils.SerializeToXML(this, writer);
        }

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
            PropertyDescriptorCollection properties = TypeDescriptor.GetProperties(this, attributes, true);
            List<PropertyDescriptor> wantProperties = new List<PropertyDescriptor>();
            foreach (PropertyDescriptor property in properties)
            {
                bool wantThisProperty = true;
                if ((_reserveExclusiveChannels) && (property.Name == "MaxChannels"))
                {
                    wantThisProperty = false;
                }
                else if ((!_reserveExclusiveChannels) && (property.Name == "ReservedChannels"))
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

        #region IComparable<AudioClipType> Members

        public int CompareTo(AudioClipType other)
        {
            return ID.CompareTo(other.ID);
        }

        #endregion
    }
}
