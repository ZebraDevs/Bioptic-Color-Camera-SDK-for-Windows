using BiopticColorCamera;
using System;
using System.Reflection;
using System.Windows.Forms;

namespace CameraSDKSampleApp
{
    public partial class About : Form
    {
        public About()
        {
            InitializeComponent();
        }

        private void BtnOk_Click(object sender, EventArgs e)
        {
            Close();
        }

        private void About_Load(object sender, EventArgs e)
        {
            var info = new AssemblyInfo();
            try
            {
                var sdkCamera = new Camera();
                sdkCamera.GetVersion(out int major, out int minor, out int patch, out int build);
                firstLine.Text = $"{info.Description}, Version: {major}.{minor}.{patch}.{build}";
            }
            catch
            {
                firstLine.Text = $"{info.Description}, Version: unavailable";
            }

            secondLine.Text = info.Copyright;
        }
    }

    public class AssemblyInfo
    {
        public string Title { get; }
        public string Description { get; }
        public string Copyright { get; }
        public string AssemblyVersion { get; }
        public string FileVersion { get; }

        public static T GetAssemblyAttribute<T>(Assembly assembly) where T : Attribute
        {
            object[] attributes = assembly.GetCustomAttributes(typeof(T), true);
            if (attributes == null || attributes.Length == 0)
            {
                return null;
            }
            return (T)attributes[0];
        }

        public AssemblyInfo()
            : this(Assembly.GetExecutingAssembly())
        {
        }

        public AssemblyInfo(Assembly assembly)
        {
            var titleAttr = GetAssemblyAttribute<AssemblyTitleAttribute>(assembly);
            if (titleAttr != null) Title = titleAttr.Title;

            var descriptionAttr = GetAssemblyAttribute<AssemblyDescriptionAttribute>(assembly);
            if (descriptionAttr != null) Description = descriptionAttr.Description;

            var copyrightAttr = GetAssemblyAttribute<AssemblyCopyrightAttribute>(assembly);
            if (copyrightAttr != null) Copyright = copyrightAttr.Copyright;

            AssemblyVersion = assembly.GetName().Version?.ToString() ?? string.Empty;

            var fileVersionAttr = GetAssemblyAttribute<AssemblyFileVersionAttribute>(assembly);
            if (fileVersionAttr != null) FileVersion = fileVersionAttr.Version;
        }
    }
}