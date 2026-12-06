cmake_minimum_required(VERSION 3.20)
set(DMT_VERSION "0.1.6" CACHE STRING "Program version")
project(DebianMirrorTester VERSION ${DMT_VERSION} LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(CURL 7.55.0 REQUIRED)

include_directories(${PROJECT_SOURCE_DIR}/include)
set(SOURCES
    src/main.cpp
    src/country.cpp
    src/mirror_fetcher.cpp
    src/performance_tester.cpp
)
add_executable(dmt ${SOURCES})
target_link_libraries(dmt PRIVATE CURL::libcurl)
if(MSVC)
    target_compile_options(dmt PRIVATE /W4 /O2)
else()
    target_compile_options(dmt PRIVATE -Wall -Wextra -Wpedantic -O3)
endif()

# CPack configuration below
option(WITH_CPACK "Enable CPack configuration for packaging" OFF)
if (WITH_CPACK)
    include(GNUInstallDirs)

    string(TIMESTAMP BUILD_DATE "%B %Y")
    configure_file(
        "${PROJECT_SOURCE_DIR}/dmt.1.in"
        "${PROJECT_BINARY_DIR}/dmt.1"
        @ONLY
    )

    install(TARGETS dmt
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )

    install(FILES "${PROJECT_BINARY_DIR}/dmt.1"
        DESTINATION ${CMAKE_INSTALL_MANDIR}/man1
    )

    set(CPACK_GENERATOR "DEB;TGZ")
    set(CPACK_PACKAGE_NAME "dmt")
    if(NOT CPACK_PACKAGE_VERSION)
        set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
    endif()
    set(CPACK_DEBIAN_PACKAGE_DEPENDS "libcurl4 (>= 7.55.0), ca-certificates")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "sukibaby (https://github.com/sukibaby/dmt/)")
    set(CPACK_PACKAGE_CONTACT "https://github.com/sukibaby/dmt/")
    set(CPACK_PACKAGE_DESCRIPTION "Debian Mirror Tester - A tool to test and rank Debian mirrors based on download speed.")
    include(CPack)
endif()

