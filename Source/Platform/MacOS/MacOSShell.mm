#include "axpch.h"
#include "Utils/PlatformShell.h"

#import <AppKit/AppKit.h>
#include <objc/objc.h>
#import <Foundation/Foundation.h>
#import <Cocoa/Cocoa.h>

namespace Axiom {
    bool PlatformShell::openWithDefaultApp(const std::filesystem::path& filePath) {
         NSString* path = [NSString stringWithUTF8String:filePath.c_str()];
         return [[NSWorkspace sharedWorkspace] openURL:[NSURL fileURLWithPath:path]];
    }

    bool PlatformShell::revealInFileExplorer(const std::filesystem::path& filePath) {
        return false;
    }

    bool PlatformShell::openURL(const std::string& url) {
        return false;
    }
}
