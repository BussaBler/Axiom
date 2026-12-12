#include "Utils/PlatformPaths.h"

#import <Foundation/Foundation.h>

#include <cstdlib>
#include <filesystem>
#include <string>

namespace Axiom {
    std::filesystem::path PlatformPaths::executablePath() {
        @autoreleasepool {
            NSString* path = [[NSBundle mainBundle] executablePath];
            return path ? std::filesystem::path([path UTF8String]) : std::filesystem::path();
        }
    }

    std::filesystem::path PlatformPaths::resourceDirectory() {
        @autoreleasepool {
            NSBundle* bundle = [NSBundle mainBundle];
            if ([[[bundle bundlePath] pathExtension] isEqualToString:@"app"]) {
                return std::filesystem::path([[bundle resourcePath] UTF8String]);
            }
        }
        return executablePath().parent_path();
    }

    std::filesystem::path PlatformPaths::userDataDirectory(const std::string& applicationName) {
        @autoreleasepool {
            NSArray<NSURL*>* urls = [[NSFileManager defaultManager] URLsForDirectory:NSApplicationSupportDirectory inDomains:NSUserDomainMask];
            if (urls.count > 0) {
                return std::filesystem::path([urls.firstObject.path UTF8String]) / applicationName;
            }
        }
        const char* home = std::getenv("HOME");
        return std::filesystem::path(home ? home : ".") / "Library" / "Application Support" / applicationName;
    }
} // namespace Axiom
