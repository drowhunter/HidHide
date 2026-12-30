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
    // A named collection of references to devices, where each group remembers for itself whether it hides the device
    // A device that is part of one or more groups is hidden only when all of these groups hide it
    struct DeviceGroup
    {
        std::wstring           name;
        std::set<std::wstring> deviceInstancePaths; // The human interface devices (child level) that are part of the group
        std::set<std::wstring> hiddenPaths;         // The subset of these that the group hides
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

    // Add the device to the group; the group adopts the current state of the device, so adding it doesn't hide or show it
    void AddDeviceToGroup(DeviceGroup& group, DevicePaths const& device, std::set<std::wstring> const& blacklist);

    // Remove the device from the group
    void RemoveDeviceFromGroup(DeviceGroup& group, DevicePaths const& device);

    // Let the group hide or show all of its devices
    void SetGroupHidden(DeviceGroup& group, bool hidden);

    // Let the group hide the specified parts of the device and show the others
    void SetGroupDeviceHidden(DeviceGroup& group, DevicePaths const& device, std::set<std::wstring> const& hiddenChildren);

    // Determine how much of the device is hidden as far as the group is concerned (NONE when it isn't in the group)
    HiddenState GroupDeviceHiddenState(DeviceGroup const& group, DevicePaths const& device);

    // Determine how much of its devices the group hides (NONE when there are no devices in the group)
    HiddenState GroupHiddenState(DeviceGroup const& group, std::vector<DevicePaths> const& devices);

    // Update the black-list so that a device is hidden only when all groups it is part of hide it; devices that aren't part of any group are left as is
    void ApplyGroups(DeviceGroups const& groups, std::vector<DevicePaths> const& devices, std::set<std::wstring>& blacklist);

    // Update the groups after a device is hidden or shown by other means, in which case it applies to all groups; returns true on changes
    bool ReconcileGroups(DeviceGroups& groups, std::vector<DevicePaths> const& devices, std::set<std::wstring> const& blacklist);

    // Strip leading and trailing white-spaces, and replace control characters
    std::wstring NormalizeGroupName(std::wstring const& name);

    // Is the (normalized) name acceptable, and is it not in use by any group but the one to ignore?
    bool GroupNameIsValid(std::wstring const& name);
    bool GroupNameIsInUse(DeviceGroups const& groups, std::wstring const& name, std::size_t ignoreIndex);
}
