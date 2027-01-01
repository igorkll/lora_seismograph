using System;
using System.Collections.Generic;
using System.Text;

namespace lora_seismograph_setup
{
    internal static class Funcs
    {
        public static double MapD(this double value,
                             double fromLow, double fromHigh,
                             double toLow, double toHigh)
        {
            return (value - fromLow) * (toHigh - toLow) / (fromHigh - fromLow) + toLow;
        }

        public static float MapF(this float value,
                            float fromLow, float fromHigh,
                            float toLow, float toHigh)
        {
            return (value - fromLow) * (toHigh - toLow) / (fromHigh - fromLow) + toLow;
        }

        public static long MapL(this long value,
                               long fromLow, long fromHigh,
                               long toLow, long toHigh)
        {
            return (value - fromLow) * (toHigh - toLow) / (fromHigh - fromLow) + toLow;
        }
    }
}
