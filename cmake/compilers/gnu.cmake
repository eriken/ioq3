# GNU style (GCC/Clang) compiler specific settings

if(NOT CMAKE_C_COMPILER_ID STREQUAL "GNU" AND NOT CMAKE_C_COMPILER_ID MATCHES "^(Apple)?Clang$")
    return()
endif()

# These are C settings; the launcher is Swift
set(C_LANGUAGES C,OBJC)

add_compile_options("$<$<COMPILE_LANGUAGE:${C_LANGUAGES}>:-Wall;-Wimplicit;-Wshadow;-Wstrict-prototypes;-Wformat=2;-Wformat-security;-Wstrict-aliasing=2;-Wmissing-format-attribute;-Wdisabled-optimization;-Werror-implicit-function-declaration>")

add_compile_options("$<$<COMPILE_LANGUAGE:${C_LANGUAGES}>:-Wno-format-zero-length;-Wno-format-nonliteral>")

# There are lots of instances of union based aliasing in the code
# that rely on the compiler not optimising them away, so disable it
add_compile_options("$<$<COMPILE_LANGUAGE:${C_LANGUAGES}>:-fno-strict-aliasing>")

# This is necessary to hide all symbols unless explicitly exported
# via the Q_EXPORT macro
add_compile_options("$<$<COMPILE_LANGUAGE:${C_LANGUAGES}>:-fvisibility=hidden>")

# Put uninitialised globals in __bss rather than __common: ld otherwise
# aligns the big ones to 32 KiB and warns when it has to cut that down
add_compile_options("$<$<COMPILE_LANGUAGE:${C_LANGUAGES}>:-fno-common>")
