# components/ntripcaster — cross-compiles the Zig ntripcaster (~/ntripcaster)
# into libntripcaster.a and links it into the firmware.
#
# The Zig backend files (io_lwip.zig / os_lwip.zig) do NOT @cImport FreeRTOS /
# lwIP headers — Zig 0.16's translate-c cannot resolve ESP-IDF newlib's
# `#include_next <sys/reent.h>` layering. Instead the FreeRTOS/lwIP primitives
# live in the C shim below (caster_os.c / caster_net.c), compiled here by the IDF
# GCC toolchain (which sees the real headers), and the Zig side just `extern fn`s
# them. So `zig build caster-lib` needs NO IDF include set at all — it emits a
# riscv32 / RVC / ilp32f archive (the ABI esp-idf uses) that links directly.

# The C shim (caster_glue.c: caster_console_write log sink; caster_os.c:
# FreeRTOS/esp_timer wrappers; caster_net.c: lwIP socket wrappers) provides every
# symbol the Zig lib imports. REQUIRES lists the components whose headers the
# shim includes.
idf_component_register(
    SRCS "caster_glue.c" "caster_os.c" "caster_net.c"
    INCLUDE_DIRS "."
    REQUIRES freertos lwip esp_timer esp_netif esp_common esp_system pthread
    # Force the shim objects (caster_console_write + caster_os/caster_net
    # wrappers) into the link: the Zig lib is the only referrer and is processed
    # after this archive, so without WHOLE_ARCHIVE these objects are dropped and
    # their symbols go unresolved.
    WHOLE_ARCHIVE
)

set(NTRIPCASTER_DIR "$ENV{HOME}/ntripcaster")

# ── build the static lib ─────────────────────────────────────────────────────
# No @cImport on the Zig side, so no IDF/newlib include set is passed — the lib
# is fully self-contained (Zig std + its own sources) and links against the C
# shim symbols at the firmware link step.
set(CASTER_LIB "${CMAKE_CURRENT_BINARY_DIR}/zig-out/lib/libntripcaster.a")
# Match esp32p4's ISA/ABI: rv32imafc, single-float (ilp32f).
set(ZIG_CPU "generic_rv32+m+a+f+c")

# Trigger a rebuild when any Zig source changes. Without a DEPENDS the OUTPUT-only
# rule runs just once (when the .a is absent), so edits to ~/ntripcaster would
# silently link a stale archive. Globbed at configure time — a *new* .zig file
# needs a reconfigure, but edits to existing ones rebuild.
file(GLOB_RECURSE _zig_srcs "${NTRIPCASTER_DIR}/src/*.zig")
list(APPEND _zig_srcs "${NTRIPCASTER_DIR}/build.zig")

add_custom_command(
    OUTPUT ${CASTER_LIB}
    COMMAND zig build caster-lib
                -Dio-backend=lwip
                -Dtarget=riscv32-freestanding
                -Dcpu=${ZIG_CPU}
                -Doptimize=ReleaseSmall
                --prefix "${CMAKE_CURRENT_BINARY_DIR}/zig-out"
                --cache-dir "${CMAKE_CURRENT_BINARY_DIR}/zig-cache"
    DEPENDS ${_zig_srcs}
    WORKING_DIRECTORY "${NTRIPCASTER_DIR}"
    COMMENT "Cross-compiling Zig ntripcaster for esp32p4"
    VERBATIM
    USES_TERMINAL
)
add_custom_target(ntripcaster_zig DEPENDS ${CASTER_LIB})
add_dependencies(${COMPONENT_LIB} ntripcaster_zig)
# Link the archive into the firmware. INTERFACE: the Zig lib has no headers of
# its own beyond caster.h (a plain C decl), so nothing to propagate but the .a.
target_link_libraries(${COMPONENT_LIB} INTERFACE ${CASTER_LIB})
