namespace lora_seismograph_setup
{
    partial class Form1
    {
        /// <summary>
        ///  Required designer variable.
        /// </summary>
        private System.ComponentModel.IContainer components = null;

        /// <summary>
        ///  Clean up any resources being used.
        /// </summary>
        /// <param name="disposing">true if managed resources should be disposed; otherwise, false.</param>
        protected override void Dispose(bool disposing)
        {
            if (disposing && (components != null))
            {
                components.Dispose();
            }
            base.Dispose(disposing);
        }

        #region Windows Form Designer generated code

        /// <summary>
        ///  Required method for Designer support - do not modify
        ///  the contents of this method with the code editor.
        /// </summary>
        private void InitializeComponent()
        {
            write = new Button();
            changevalue = new TrackBar();
            label1 = new Label();
            currentvalue = new Label();
            label2 = new Label();
            label3 = new Label();
            rawvalue = new Label();
            status = new Label();
            reset = new Button();
            label4 = new Label();
            label5 = new Label();
            ((System.ComponentModel.ISupportInitialize)changevalue).BeginInit();
            SuspendLayout();
            // 
            // write
            // 
            write.Location = new Point(308, 359);
            write.Name = "write";
            write.Size = new Size(169, 79);
            write.TabIndex = 0;
            write.Text = "Write";
            write.UseVisualStyleBackColor = true;
            write.Click += button1_Click;
            // 
            // changevalue
            // 
            changevalue.Location = new Point(12, 71);
            changevalue.Maximum = 10000;
            changevalue.Name = "changevalue";
            changevalue.Size = new Size(776, 80);
            changevalue.TabIndex = 1;
            changevalue.Scroll += changevalue_Scroll;
            // 
            // label1
            // 
            label1.AutoSize = true;
            label1.Font = new Font("Segoe UI", 15.8571434F, FontStyle.Regular, GraphicsUnit.Point, 0);
            label1.ForeColor = SystemColors.Control;
            label1.Location = new Point(12, 18);
            label1.Name = "label1";
            label1.Size = new Size(187, 50);
            label1.TabIndex = 2;
            label1.Text = "Sensitivity";
            // 
            // currentvalue
            // 
            currentvalue.AutoSize = true;
            currentvalue.Font = new Font("Segoe UI", 15.8571434F, FontStyle.Regular, GraphicsUnit.Point, 0);
            currentvalue.ForeColor = SystemColors.Control;
            currentvalue.Location = new Point(352, 154);
            currentvalue.Name = "currentvalue";
            currentvalue.Size = new Size(42, 50);
            currentvalue.TabIndex = 3;
            currentvalue.Text = "0";
            // 
            // label2
            // 
            label2.AutoSize = true;
            label2.Font = new Font("Segoe UI", 15.8571434F, FontStyle.Regular, GraphicsUnit.Point, 0);
            label2.ForeColor = SystemColors.Control;
            label2.Location = new Point(12, 154);
            label2.Name = "label2";
            label2.Size = new Size(334, 50);
            label2.TabIndex = 4;
            label2.Text = "Current sensitivity: ";
            // 
            // label3
            // 
            label3.AutoSize = true;
            label3.Font = new Font("Segoe UI", 15.8571434F, FontStyle.Regular, GraphicsUnit.Point, 0);
            label3.ForeColor = SystemColors.Control;
            label3.Location = new Point(12, 204);
            label3.Name = "label3";
            label3.Size = new Size(328, 50);
            label3.TabIndex = 5;
            label3.Text = "Raw writing value: ";
            // 
            // rawvalue
            // 
            rawvalue.AutoSize = true;
            rawvalue.Font = new Font("Segoe UI", 15.8571434F, FontStyle.Regular, GraphicsUnit.Point, 0);
            rawvalue.ForeColor = SystemColors.Control;
            rawvalue.Location = new Point(352, 204);
            rawvalue.Name = "rawvalue";
            rawvalue.Size = new Size(42, 50);
            rawvalue.TabIndex = 6;
            rawvalue.Text = "0";
            // 
            // status
            // 
            status.AutoSize = true;
            status.Font = new Font("Segoe UI", 15.8571434F, FontStyle.Regular, GraphicsUnit.Point, 0);
            status.ForeColor = SystemColors.Control;
            status.Location = new Point(12, 291);
            status.Name = "status";
            status.Size = new Size(120, 50);
            status.TabIndex = 7;
            status.Text = "status";
            // 
            // reset
            // 
            reset.Location = new Point(657, 154);
            reset.Name = "reset";
            reset.Size = new Size(131, 40);
            reset.TabIndex = 8;
            reset.Text = "Reset";
            reset.UseVisualStyleBackColor = true;
            reset.Click += reset_Click;
            // 
            // label4
            // 
            label4.AutoSize = true;
            label4.Font = new Font("Segoe UI", 11.1428576F, FontStyle.Regular, GraphicsUnit.Point, 0);
            label4.ForeColor = SystemColors.Control;
            label4.Location = new Point(707, 114);
            label4.Name = "label4";
            label4.Size = new Size(81, 37);
            label4.TabIndex = 9;
            label4.Text = "HIGH";
            // 
            // label5
            // 
            label5.AutoSize = true;
            label5.Font = new Font("Segoe UI", 11.1428576F, FontStyle.Regular, GraphicsUnit.Point, 0);
            label5.ForeColor = SystemColors.Control;
            label5.Location = new Point(12, 114);
            label5.Name = "label5";
            label5.Size = new Size(73, 37);
            label5.TabIndex = 10;
            label5.Text = "LOW";
            // 
            // Form1
            // 
            AutoScaleDimensions = new SizeF(12F, 30F);
            AutoScaleMode = AutoScaleMode.Font;
            BackColor = SystemColors.WindowFrame;
            ClientSize = new Size(800, 450);
            Controls.Add(label5);
            Controls.Add(label4);
            Controls.Add(reset);
            Controls.Add(status);
            Controls.Add(rawvalue);
            Controls.Add(label3);
            Controls.Add(label2);
            Controls.Add(currentvalue);
            Controls.Add(label1);
            Controls.Add(changevalue);
            Controls.Add(write);
            FormBorderStyle = FormBorderStyle.FixedSingle;
            Name = "Form1";
            StartPosition = FormStartPosition.CenterScreen;
            Text = "Lora seismograph setup";
            ((System.ComponentModel.ISupportInitialize)changevalue).EndInit();
            ResumeLayout(false);
            PerformLayout();
        }

        #endregion

        private Button write;
        private TrackBar changevalue;
        private Label label1;
        private Label currentvalue;
        private Label label2;
        private Label label3;
        private Label rawvalue;
        private Label status;
        private Button reset;
        private Label label4;
        private Label label5;
    }
}
