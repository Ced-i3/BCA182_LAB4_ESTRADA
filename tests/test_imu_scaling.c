#include "sensors.h"
/* Compile-time tests exercise the same integer expressions used by the firmware. */
_Static_assert(IMU_GYRO_MDPS(328) == 10000, "positive gyro scaling");
_Static_assert(IMU_GYRO_MDPS(-328) == -10000, "negative gyro scaling");
_Static_assert(IMU_GYRO_MDPS(32767) == 998993, "gyro upper endpoint");
_Static_assert(IMU_GYRO_MDPS(-32768) == -999024, "gyro lower endpoint");
_Static_assert(IMU_ACCEL_MG(8192) == 1000, "positive accelerometer scaling");
_Static_assert(IMU_ACCEL_MG(-8192) == -1000, "negative accelerometer scaling");
_Static_assert(IMU_ACCEL_MG(32767) == 3999, "accelerometer upper endpoint");
_Static_assert(IMU_ACCEL_MG(-32768) == -4000, "accelerometer lower endpoint");
