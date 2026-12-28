// include/UltraCanvasVirtualFSText.h
// What a failed VirtualFS call says to a person, in their language.
//
// VirtualFSResultToString is the English one, for logs and for programs
// without a user interface: VirtualFS stands alone and links no
// translations. A window shows VirtualFSResultText.
//
//   ReportError(TrF("Deleting inside {0} failed: {1}", archive, VirtualFSResultText(result)));
//
// Version: 1.0.0
// Last Modified: 2026-12-27
// Author: UltraCanvas Framework
#pragma once

#include "UltraLocalisation/UltraLocalisation.h"

#include <VirtualFS/VirtualFSTypes.h>

#include <string>

namespace UltraCanvas {

    // A few words for the end of a sentence or for brackets.
    inline std::string VirtualFSResultText(VirtualFS::VirtualFSResult result) {
        using VirtualFS::VirtualFSResult;
        switch (result) {
            case VirtualFSResult::Ok:                 return Tr("no error");
            case VirtualFSResult::NotFound:           return Tr("not found");
            case VirtualFSResult::AccessDenied:       return Tr("access was refused");
            case VirtualFSResult::InvalidPath:        return Tr("the path is not valid");
            case VirtualFSResult::NotSupported:       return Tr("this is not supported");
            case VirtualFSResult::AlreadyExists:      return Tr("it exists already");
            case VirtualFSResult::NotEmpty:           return Tr("the folder is not empty");
            case VirtualFSResult::Cancelled:          return Tr("called off");
            case VirtualFSResult::ArchiveNotOpen:     return Tr("the archive is not open");
            case VirtualFSResult::ArchiveCorrupt:     return Tr("the archive is damaged");
            case VirtualFSResult::ArchiveUnsupported: return Tr("this kind of archive is not supported");
            case VirtualFSResult::PasswordRequired:   return Tr("a password is needed");
            case VirtualFSResult::PasswordIncorrect:  return Tr("the password is wrong");
            case VirtualFSResult::ArchiveReadOnly:    return Tr("the archive cannot be changed");
            case VirtualFSResult::ArchiveFull:        return Tr("the archive is full");
            case VirtualFSResult::ReadError:
            case VirtualFSResult::SeekError:          return Tr("reading failed");
            case VirtualFSResult::WriteError:         return Tr("writing failed");
            case VirtualFSResult::DiskFull:           return Tr("the disk is full");
            case VirtualFSResult::FileInUse:          return Tr("the file is in use");
            case VirtualFSResult::OutOfMemory:        return Tr("there is not enough memory");
            case VirtualFSResult::TooManyOpenFiles:   return Tr("too many files are open");
            case VirtualFSResult::TooLarge:           return Tr("it is too large to be opened in memory");
            case VirtualFSResult::ProviderNotFound:   return Tr("nothing in this program opens this format");
            case VirtualFSResult::LibraryMissing:     return Tr("a library this needs is missing");
            // What is left is a fault in a program, not something a person can
            // act on: the words a bug report is searched for.
            default:                                  return VirtualFS::VirtualFSResultToString(result);
        }
    }

} // namespace UltraCanvas
