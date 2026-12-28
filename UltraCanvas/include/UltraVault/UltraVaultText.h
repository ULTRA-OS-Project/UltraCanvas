// include/UltraVault/UltraVaultText.h
// Why an application's credential vault did not open, in the person's
// language: DeviceKeyVault::DescribeUnlockStatus, which is English and stays
// so for logs, for a window. Header-only - the vault itself links no
// translations.
//
//   TrF("cannot open the credential vault: {0}", UltraVault::UnlockStatusText(vault.GetLastUnlockStatus()))
//
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework / ULTRA OS
#pragma once

#include <UltraLocalisation/UltraLocalisation.h>
#include <UltraVault/UltraVaultDeviceKeyVault.h>

#include <string>

namespace UltraVault {

// The end of a sentence, without a full stop.
inline std::string UnlockStatusText(UnlockStatus status) {
    using UltraCanvas::Tr;
    switch (status) {
        case UnlockStatus::Ok:
            return Tr("the vault is open");
        case UnlockStatus::WrongPassphrase:
            return Tr("the key does not open it - a wrong password, or the vault file was changed");
        case UnlockStatus::Unavailable:
            return Tr("this build has no encryption library, so it cannot keep passwords");
        case UnlockStatus::IoError:
            return Tr("the vault folder or its files cannot be read or written");
        case UnlockStatus::Locked:
            return Tr("the vault was made with a master password: it has to be unlocked with "
                      "that password once");
    }
    return DeviceKeyVault::DescribeUnlockStatus(status);
}

} // namespace UltraVault
