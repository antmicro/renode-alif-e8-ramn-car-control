using System;

using Antmicro.Renode.Core.CAN;
using Antmicro.Renode.Logging;
using Antmicro.Renode.Peripherals.Sensors;
using Antmicro.Renode.Utilities;

namespace Antmicro.Renode.Peripherals.CAN
{
    public class CarlaAccelerationToADXL372 : ICAN
    {
        public CarlaAccelerationToADXL372(ADXL372 sensor, uint canId = 0x3A0)
        {
            this.sensor = sensor;
            this.canId = canId;
        }

        public void OnFrameReceived(CANMessageFrame message)
        {
            if(message.ExtendedFormat || message.RemoteFrame || message.Id != canId)
            {
                return;
            }
            if(message.Data.Length < 8)
            {
                this.WarningLog("Acceleration frame too short: {0} bytes", message.Data.Length);
                return;
            }

            sensor.AccelerationX = ToSensorRange((short)BitHelper.ToUInt16(message.Data, 0, reverse: false));
            sensor.AccelerationY = ToSensorRange((short)BitHelper.ToUInt16(message.Data, 2, reverse: false));
            sensor.AccelerationZ = ToSensorRange((short)BitHelper.ToUInt16(message.Data, 4, reverse: false));
            LastFrame = BitHelper.ToUInt16(message.Data, 6, reverse: false);

            this.NoisyLog("Frame {0}: X={1:F2}g Y={2:F2}g Z={3:F2}g",
                LastFrame, sensor.AccelerationX, sensor.AccelerationY, sensor.AccelerationZ);
        }

        public void Reset()
        {
            LastFrame = 0;
        }

        public ushort LastFrame { get; private set; }

        public event Action<CANMessageFrame> FrameSent { add {} remove {} }

        // The CAN signal carries +-327 g, but the ADXL372 is specified for +-200 g
        // and the model's 12-bit output would wrap around beyond ~204.7 g
        private double ToSensorRange(short centiG)
        {
            var g = centiG / 100.0;
            var clamped = Math.Clamp(g, -MaxAccelerationG, MaxAccelerationG);
            if(clamped != g)
            {
                this.DebugLog("Clamping {0:F2}g to {1:F0}g", g, clamped);
            }
            return clamped;
        }

        private readonly ADXL372 sensor;
        private readonly uint canId;

        private const double MaxAccelerationG = 200;
    }
}
