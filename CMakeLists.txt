cmake_minimum_required(VERSION 3.20)
project(kwin-ledborder VERSION 1.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
include(KDEInstallDirs)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)

find_package(Qt6 6.6 REQUIRED COMPONENTS Core Gui Widgets DBus)
find_package(KF6 6.0 REQUIRED COMPONENTS Config CoreAddons KCMUtils)
find_package(KWin REQUIRED)

# the effect
kcoreaddons_add_plugin(ledborder INSTALL_NAMESPACE "kwin/effects/plugins"
    SOURCES main.cpp ledborder.cpp ledborder.h)
target_link_libraries(ledborder PRIVATE KWin::kwin KF6::ConfigCore Qt6::Gui)

# its settings page
kcoreaddons_add_plugin(kwin_ledborder_config INSTALL_NAMESPACE "kwin/effects/configs"
    SOURCES ledborder_config.cpp)
target_link_libraries(kwin_ledborder_config PRIVATE KF6::KCMUtils KF6::ConfigCore Qt6::Widgets Qt6::DBus)
