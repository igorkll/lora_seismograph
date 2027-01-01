using System;
using System.IO.Ports;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace lora_seismograph_setup
{
    public partial class Form1 : Form
    {
        string controled_port = "";

        public Form1()
        {
            InitializeComponent();

            update_status();
        }

        private void update_status()
        {
            if (controled_port == "")
            {
                status.Text = "Device not connected";
                status.ForeColor = Color.Red;
            }
            else
            {
                status.Text = "Device connected: " + controled_port;
                status.ForeColor = Color.Green;
            }
        }

        private void button1_Click(object sender, EventArgs e)
        {

        }

        private const int WM_DEVICECHANGE = 0x0219;
        private const int DBT_DEVICEARRIVAL = 0x8000;
        private const int DBT_DEVICEREMOVECOMPLETE = 0x8004;

        protected override void WndProc(ref Message m)
        {
            base.WndProc(ref m);

            if (m.Msg == WM_DEVICECHANGE)
            {
                int eventType = m.WParam.ToInt32();
                if (eventType == DBT_DEVICEARRIVAL || eventType == DBT_DEVICEREMOVECOMPLETE)
                {
                    RefreshPortList();
                }
            }
        }

        private void RefreshPortList()
        {
            string[] ports = SerialPort.GetPortNames();
            
        }
    }
}
