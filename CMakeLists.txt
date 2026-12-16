cmake_minimum_required(VERSION 3.16)

project(kwin-effect-mercury VERSION 4.0.0 LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.0 REQUIRED NO_MODULE)
set(CMAKE_MODULE_PATH ${ECM_MODULE_PATH} ${CMAKE_MODULE_PATH})

include(KDEInstallDirs6)
include(KDECMakeSettings)
include(KDECompilerSettings NO_POLICY_SCOPE)
include(ECMSetupQtPluginMacroNames)

# Teach AUTOMOC about the effect factory macros, so the plugin factory's
# Q_OBJECT is moc'ed properly.
ecm_setup_qtplugin_macro_names(
    JSON_ARG2 "KWIN_EFFECT_FACTORY"
    JSON_ARG3
        "KWIN_EFFECT_FACTORY_ENABLED"
        "KWIN_EFFECT_FACTORY_SUPPORTED"
    JSON_ARG4
        "KWIN_EFFECT_FACTORY_SUPPORTED_ENABLED"
)

find_package(Qt6 6.7 REQUIRED COMPONENTS Core Gui Widgets)
find_package(KF6 6.0 REQUIRED COMPONENTS CoreAddons Config)
find_package(KWin REQUIRED)

# find_package() normally provides this, but fall back to the installed header.
if(NOT KWin_VERSION)
    find_path(KWIN_CONFIG_INCLUDE_DIR kwin/config-kwin.h)
    if(KWIN_CONFIG_INCLUDE_DIR)
        file(STRINGS "${KWIN_CONFIG_INCLUDE_DIR}/kwin/config-kwin.h" _kwin_version_line REGEX "KWIN_VERSION_STRING")
        string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" KWin_VERSION "${_kwin_version_line}")
    endif()
endif()
if(NOT KWin_VERSION)
    message(WARNING "Could not detect the KWin version, assuming 6.7 or newer")
    set(KWin_VERSION 6.7.0)
endif()

kcoreaddons_add_plugin(mercury
    SOURCES
        src/mercury.cpp
        src/mercury_main.cpp
    INSTALL_NAMESPACE "kwin/effects/plugins"
)

# KWin 6.7 replaced the presentTime argument of the pre-paint hooks with
# RenderView, and made generateCustomShader() return nullptr on failure.
if(KWin_VERSION VERSION_GREATER_EQUAL 6.7)
    target_compile_definitions(mercury PRIVATE MERCURY_KWIN_6_7_API=1)
endif()

target_compile_definitions(mercury PRIVATE MERCURY_VERSION="${PROJECT_VERSION}")

target_link_libraries(mercury PRIVATE
    KWin::kwin
    Qt6::Core
    Qt6::Gui
    KF6::ConfigCore
)

# The licence file is installed by the distribution packages, which each have
# their own convention for it, so it is deliberately not installed here.
