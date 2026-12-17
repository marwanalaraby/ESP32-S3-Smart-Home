#pragma once
#include "e2_config.h"
#include "m2_hardware_config.h"
#include "m6_hardware_config.h"
#include "commissioned_profile.h"
namespace activation_contract {
constexpr bool kAny=e2_config::kHardwareIoEnabled || m2_hardware_config::kSensorReadingsEnabled ||
    m2_hardware_config::kRelayHardwareEnabled || m2_hardware_config::kStripHardwareEnabled ||
    m6_hardware_config::kBh1750HardwareEnabled || m6_hardware_config::kLimitHardwareEnabled ||
    m6_hardware_config::kMotorHardwareEnabled;
#if defined(SMART_HOME_TARGET_NANO)
constexpr hardware::Board kTarget=hardware::Board::NanoM;
#else
constexpr hardware::Board kTarget=hardware::Board::Unknown;
#endif
using Contract=hardware::ActivationContract<kAny,kTarget,commissioned::kSchema,commissioned::kRecord>;
static_assert(sizeof(Contract)>0,"Physical gates require the reviewed actual-board commissioning contract");
}
