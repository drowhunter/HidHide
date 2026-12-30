// SPDX-License-Identifier: MIT
#include <gtest/gtest.h>

#include "DeviceGroups.h"

using namespace HidHide;

namespace
{
    // A wheel with two HID devices whose container can be hidden, and a pad with an XInput node whose container can't
    DevicePaths const Wheel{ L"USB\\WHEEL", true, {}, { L"HID\\WHEEL1", L"HID\\WHEEL2" } };
    DevicePaths const Pad{ L"USB\\PAD", false, { L"USB\\PAD_XUSB" }, { L"HID\\PAD" } };
    DevicePaths const Mouse{ L"", false, {}, { L"HID\\MOUSE" } };
    std::vector<DevicePaths> const AllDevices{ Wheel, Pad, Mouse };

    DeviceGroup RacingGroup()
    {
        DeviceGroup group{ L"Racing", {} };
        AddDeviceToGroup(group, Wheel);
        AddDeviceToGroup(group, Pad);
        return (group);
    }
}

TEST(DeviceGroups, HideGroup_onlyAffectsItsDevices)
{
    std::set<std::wstring> blacklist{ L"HID\\MOUSE", L"HID\\UNKNOWN" };
    SetGroupHidden(RacingGroup(), AllDevices, true, blacklist);
    EXPECT_EQ((std::set<std::wstring>{ L"HID\\MOUSE", L"HID\\UNKNOWN", L"USB\\WHEEL", L"HID\\WHEEL1", L"HID\\WHEEL2", L"USB\\PAD_XUSB", L"HID\\PAD" }), blacklist);

    SetGroupHidden(RacingGroup(), AllDevices, false, blacklist);
    EXPECT_EQ((std::set<std::wstring>{ L"HID\\MOUSE", L"HID\\UNKNOWN" }), blacklist);
}

TEST(DeviceGroups, GroupHiddenState_followsTheBlacklist)
{
    auto const group{ RacingGroup() };
    std::set<std::wstring> blacklist;
    EXPECT_EQ(HiddenState::NONE, GroupHiddenState(group, AllDevices, blacklist));

    // Partially hiding a single device
    blacklist.emplace(L"HID\\WHEEL1");
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(group, AllDevices, blacklist));

    // Completely hiding a single device
    HideDevice(Wheel, blacklist);
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(group, AllDevices, blacklist));

    HideDevice(Pad, blacklist);
    EXPECT_EQ(HiddenState::ALL, GroupHiddenState(group, AllDevices, blacklist));
}

TEST(DeviceGroups, GroupHiddenState_emptyGroup)
{
    EXPECT_EQ(HiddenState::NONE, GroupHiddenState(DeviceGroup{ L"Empty", {} }, AllDevices, { L"HID\\MOUSE" }));
}

TEST(DeviceGroups, GroupsSharingADevice_reflectEachOther)
{
    DeviceGroup other{ L"Other", {} };
    AddDeviceToGroup(other, Pad);
    std::set<std::wstring> blacklist;
    SetGroupHidden(RacingGroup(), AllDevices, true, blacklist);
    EXPECT_EQ(HiddenState::ALL, GroupHiddenState(other, AllDevices, blacklist));
    SetGroupHidden(other, AllDevices, false, blacklist);
    EXPECT_EQ(HiddenState::SOME, GroupHiddenState(RacingGroup(), AllDevices, blacklist));
}

TEST(DeviceGroups, DeviceHiddenState_containerOrXusbHidesTheWholeDevice)
{
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Wheel, { L"USB\\WHEEL" }));
    EXPECT_EQ(HiddenState::ALL, DeviceHiddenState(Pad, { L"USB\\PAD_XUSB" }));
    EXPECT_EQ(HiddenState::NONE, DeviceHiddenState(Mouse, { L"" }));
}

TEST(DeviceGroups, RemoveDevice)
{
    auto group{ RacingGroup() };
    RemoveDeviceFromGroup(group, Wheel);
    EXPECT_FALSE(GroupContainsDevice(group, Wheel));
    EXPECT_TRUE(GroupContainsDevice(group, Pad));
}

TEST(DeviceGroups, Names)
{
    EXPECT_EQ(L"Sim Racing", NormalizeGroupName(L"  Sim\tRacing \r\n"));
    EXPECT_FALSE(GroupNameIsValid(NormalizeGroupName(L"   ")));
    EXPECT_FALSE(GroupNameIsValid(std::wstring(MaximumGroupNameLength + 1, L'x')));

    DeviceGroups const groups{ RacingGroup() };
    EXPECT_TRUE(GroupNameIsInUse(groups, L"RACING", 1));
    EXPECT_FALSE(GroupNameIsInUse(groups, L"RACING", 0)); // Renaming a group to itself
    EXPECT_FALSE(GroupNameIsInUse(groups, L"Race", 1));
}
