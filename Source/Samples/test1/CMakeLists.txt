add_falcor_executable(test1)

target_sources(test1 PRIVATE
    test1.cpp
    test1.h
    test1.slang
    test1.3d.slang
    jeep.jpg
)

target_include_directories(test1 PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}/../../RenderPasses
)


add_dependencies(test1 testslang1)

target_copy_shaders(test1 Samples/test1)

target_source_group(test1 "Samples")
