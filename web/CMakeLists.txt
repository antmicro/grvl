# grvl.wasm has the library and no application, grvl.js runs it in a page.
add_executable(grvl_web "${PROJECT_SOURCE_DIR}/src/platform/Web.cpp")
target_link_libraries(grvl_web PRIVATE grvl grvl_options setjmp)
set_target_properties(grvl_web PROPERTIES CXX_STANDARD 20
                                          CXX_EXTENSIONS OFF
                                          OUTPUT_NAME "grvl"
                                          SUFFIX ".wasm")
target_link_options(grvl_web PRIVATE
    -mexec-model=reactor
    -Wl,--export=malloc,--export=free
    -Wl,-z,stack-size=1048576
    $<$<NOT:$<CONFIG:Debug>>:-Wl,--strip-all>
)

configure_file(grvl.js grvl.js COPYONLY)
