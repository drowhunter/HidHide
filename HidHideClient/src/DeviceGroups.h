// SPDX-License-Identifier: MIT
// DeviceGroups.h
// Named groups of devices, and the rules for hiding and showing a device. Free of UI and driver dependencies so it can be unit tested.
#pragma once

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace HidHide
{
    // A named collection of devices. A group only remembers which devices belong to it; whether these are hidden is solely determined by the black-list
    struct DeviceGroup
    {
        std::wstring           name;
        std::set<std::wstring> deviceInstancePaths; // The human interface devices (child level) that are part of the group
    };

    typedef std::vector<DeviceGroup> DeviceGroups;

    // A top-level entry in the device tree expressed in the device instance paths that matter for hiding it
    struct DevicePaths
    {
        std::wstring           baseContainer;                     // Empty for a stand-alone device
        bool                   baseContainerCanBeHidden{ false }; // True when the base container solely consists of human interface devices
        std::set<std::wstring> xusb;                              // The XInput device nodes (if any)
        std::set<std::wstring> children;                          // The human interface devices
    };

    // How much of a device, or of a group of devices, is hidden
    enum class HiddenState
    {
        NONE,
        SOME,
        ALL
    };

    // The longest group name accepted
    constexpr std::size_t MaximumGroupNameLength{ 40 };

    // Add everything needed for hiding the device to the black-list
    void HideDevice(DevicePaths const& device, std::set<std::wstring>& blacklist);

    // Remove everything related to the device from the black-list
    void ShowDevice(DevicePaths const& device, std::set<std::wstring>& blacklist);

    // Determine how much of the device is hidden
    HiddenState DeviceHiddenState(DevicePaths const& device, std::set<std::wstring> const& blacklist);

    // Is the device part of the group?
    bool GroupContainsDevice(DeviceGroup const& group, DevicePaths const& device);

    // Add the device to, or remove the device from the group
    void AddDeviceToGroup(DeviceGroup& group, DevicePaths const& device);
    void RemoveDeviceFromGroup(DeviceGroup& group, DevicePaths const& device);

    // Hide or show all devices that are part of the group
    void SetGroupHidden(DeviceGroup const& group, std::vector<DevicePaths> const& devices, bool hidden, std::set<std::wstring>& blacklist);

    // Determine how much of the group is hidden (NONE when there are no devices in the group)
    HiddenState GroupHiddenState(DeviceGroup const& group, std::vector<DevicePaths> const& devices, std::set<std::wstring> const& blacklist);

    // Strip leading and trailing white-spaces, and replace control characters
    std::wstring NormalizeGroupName(std::wstring const& name);

    // Is the (normalized) name acceptable, and is it not in use by any group but the one to ignore?
    bool GroupNameIsValid(std::wstring const& name);
    bool GroupNameIsInUse(DeviceGroups const& groups, std::wstring const& name, std::size_t ignoreIndex);
}
