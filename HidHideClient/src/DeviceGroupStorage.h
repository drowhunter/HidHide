// SPDX-License-Identifier: MIT
// DeviceGroupStorage.h
#pragma once
#include "DeviceGroups.h"

namespace HidHide
{
    // Load the device groups of the current user
    DeviceGroups LoadDeviceGroups();

    // Save the device groups of the current user
    void SaveDeviceGroups(_In_ DeviceGroups const& groups);
}
