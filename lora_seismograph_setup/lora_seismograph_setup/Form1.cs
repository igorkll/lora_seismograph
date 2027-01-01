using System;
using System.IO.Ports;
using System.Runtime.InteropServices;
using System.Windows.Forms;

namespace lora_seismograph_setup
{
    public partial class Form1 : Form
    {
        string controled_port = "";
        SerialPort? controled_port_obj = null;
        int sensitivity = 0;

        const int sensitivity_min = 5000;
        const int sensitivity_max = 1;
        const int rawvalue_default = 60;
        const string find_str = "detector_detects_min: ";

        string[] old_ports;

        private readonly System.Windows.Forms.Timer _portCheckTimer = new() { Interval = 300 };


        public Form1()
        {
            InitializeComponent();
            update_status();
            old_ports = SerialPort.GetPortNames();
            set_rawvalue(rawvalue_default);

            _portCheckTimer.Tick += (s, e) =>
            {
                _portCheckTimer.Stop();
                selectNewPort();
            };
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
            WriteDataToDevice();
        }

        private void WriteDataToDevice()
        {
            if (controled_port_obj == null || !controled_port_obj.IsOpen)
            {
                MessageBox.Show("Device not connected", "Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            try
            {
                controled_port_obj.WriteLine(get_rawvalue().ToString());
            }
            catch (TimeoutException)
            {
                MessageBox.Show("Write timeout", "Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }
            catch (IOException ex)
            {
                MessageBox.Show($"IO Error: {ex.Message}", "Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
                return;
            }

            MessageBox.Show($"Data writed to device", "Error", MessageBoxButtons.OK, MessageBoxIcon.Information);
        }

        private const int WM_DEVICECHANGE = 0x0219;
        private const int DBT_DEVNODES_CHANGED = 0x0007;
        private const int DBT_DEVICEARRIVAL = 0x8000;
        private const int DBT_DEVICEREMOVECOMPLETE = 0x8004;

        protected override void WndProc(ref Message m)
        {
            base.WndProc(ref m);

            if (m.Msg == WM_DEVICECHANGE)
            {
                int eventType = m.WParam.ToInt32();
                if (eventType == DBT_DEVNODES_CHANGED ||
                    eventType == DBT_DEVICEARRIVAL ||
                    eventType == DBT_DEVICEREMOVECOMPLETE)
                {
                    _portCheckTimer.Stop();
                    _portCheckTimer.Start();
                }
            }
        }

        private void open_port()
        {
            if (controled_port_obj != null && controled_port_obj.IsOpen) return;

            try
            {
                controled_port_obj = new SerialPort
                {
                    PortName = controled_port,
                    BaudRate = 9600,
                    Parity = Parity.None,
                    DataBits = 8,
                    StopBits = StopBits.One,
                    Handshake = Handshake.None,
                    ReadTimeout = 50,
                    WriteTimeout = 50,
                    NewLine = "\n"
                };

                controled_port_obj.DataReceived += SerialPort_DataReceived;
                controled_port_obj.Open();
            }
            catch (Exception ex)
            {
                MessageBox.Show("Failed to open port", "Error", MessageBoxButtons.OK, MessageBoxIcon.Error);
            }
        }

        private void close_port()
        {
            if (controled_port_obj == null) return;
            try
            {
                if (controled_port_obj.IsOpen)
                    controled_port_obj.Close();
            }
            catch (Exception ex)
            {
            }
            controled_port_obj = null;
        }

        private void SerialPort_DataReceived(object sender, SerialDataReceivedEventArgs e)
        {
            var sp = (SerialPort)sender;

            try
            {
                string data = sp.ReadExisting();

                int i = data.IndexOf(find_str);
                if (i >= 0)
                {
                    i += find_str.Length;
                    int end = data.IndexOfAny(new[] { '\r', '\n' }, i);
                    string num = (end >= 0 ? data.Substring(i, end - i) : data.Substring(i)).Trim();
                    if (int.TryParse(num, out int value))
                    {
                        BeginInvoke(new Action(() => { set_rawvalue(value); }));
                    }
                }
            }
            catch (IOException)
            {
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
                        open_port();
                        break;
                    }
                }
            }
            else if (Array.IndexOf(ports, controled_port) < 0)
            {
                controled_port = "";
                update_status();
                close_port();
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
            WriteDataToDevice();
        }
    }
}
