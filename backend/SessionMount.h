// SPDX-License-Identifier: Apache-2.0
#pragma once
#include "Core/MountOptions.h"
#include "Volume/VolumeInfo.h"

namespace VeraCrypt {
namespace SessionMount {
    shared_ptr<VolumeInfo> Mount(const MountOptions &options);
    void Dismount(const VolumeInfo &info);
    VolumeDiscoveryResult Discover(const VolumePath &path);
}
}
