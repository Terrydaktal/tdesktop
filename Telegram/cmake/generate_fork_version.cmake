function(generate_fork_version target_name)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)

    set(version_dir "${CMAKE_CURRENT_BINARY_DIR}/gen/fork_version/$<CONFIG>")
    add_custom_target(${target_name}_fork_version_data
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_SOURCE_DIR}/scripts/generate_fork_version.py"
            "${version_dir}"
        BYPRODUCTS
            "${version_dir}/fork_version_data.h"
            "${version_dir}/BUILD-ID"
            "${version_dir}/BUILD-VERSION"
            "${version_dir}/BUILD-VERSION.json"
            "${version_dir}/SOURCE-COMMIT"
            "${version_dir}/SOURCE-VERSION"
            "${version_dir}/SOURCE-VERSION.json"
        COMMENT "Generating fork build version (${target_name})"
        VERBATIM)

    add_library(${target_name}_fork_version OBJECT "${src_loc}/core/fork_version.cpp")
    target_include_directories(${target_name}_fork_version PRIVATE "${version_dir}")
    add_dependencies(${target_name}_fork_version ${target_name}_fork_version_data)
    target_link_libraries(${target_name} PRIVATE ${target_name}_fork_version)
endfunction()
