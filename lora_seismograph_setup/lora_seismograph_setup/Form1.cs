using System;
using System.IO.Ports;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace lora_seismograph_setup
{
    public partial class Form1 : Form
    {
        string controled_port = "";
        int sensitivity = 0;

        const int sensitivity_min = 500;
        const int sensitivity_max = 1;
        const int rawvalue_default = 60;

        string[] old_ports;

        public Form1()
        {
            InitializeComponent();
            update_status();
            old_ports = SerialPort.GetPortNames();
            set_rawvalue(rawvalue_default);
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

            currentvalue.Text = sensitivity.ToString();
            rawvalue.Text = get_rawvalue().ToString();
        }

        private int get_rawvalue()
        {
            return (int)Funcs.MapF(sensitivity, changevalue.Minimum, changevalue.Maximum, sensitivity_min, sensitivity_max);
        }

        private void set_rawvalue(int raw_value)
        {
            sensitivity = (int)Funcs.MapF(raw_value, sensitivity_min, sensitivity_max, changevalue.Minimum, changevalue.Maximum);
            changevalue.Value = sensitivity;
            update_status();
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
                    selectNewPort();
                }
            }
        }

        private void selectNewPort()
        {
            string[] ports = SerialPort.GetPortNames();

            if (controled_port == "")
            {
                for (int i = ports.Length - 1; i >= 0; i--)
                {
                    if (Array.IndexOf(old_ports, ports[i]) < 0)
                    {
                        controled_port = ports[i];
                        update_status();
                        break;
                    }
                }
            }
            else if (Array.IndexOf(ports, controled_port) < 0)
            {
                controled_port = "";
                update_status();
            }

            old_ports = ports;
        }

        private void changevalue_Scroll(object sender, EventArgs e)
        {
            sensitivity = (int)changevalue.Value;
            update_status();
        }

        private void reset_Click(object sender, EventArgs e)
        {
            set_rawvalue(rawvalue_default);
        }
    }
}
