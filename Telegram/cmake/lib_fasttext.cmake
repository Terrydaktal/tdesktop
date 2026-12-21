include(FetchContent)
FetchContent_Declare(fasttext
    URL https://codeload.github.com/facebookresearch/fastText/tar.gz/refs/tags/v0.9.2
    URL_HASH SHA256=7ea4edcdb64bfc6faaaec193ef181bdc108ee62bb6a04e48b2e80b639a99e27e
    SOURCE_SUBDIR src
)
FetchContent_MakeAvailable(fasttext)

add_library(lib_fasttext STATIC)
init_non_host_target(lib_fasttext cxx_std_17 "(external)")
add_library(tdesktop::lib_fasttext ALIAS lib_fasttext)
nice_target_sources(lib_fasttext ${fasttext_SOURCE_DIR}/src
PRIVATE
    args.cc
    densematrix.cc
    dictionary.cc
    fasttext.cc
    loss.cc
    matrix.cc
    meter.cc
    model.cc
    productquantizer.cc
    quantmatrix.cc
    utils.cc
    vector.cc
)
if (MSVC)
    target_compile_options(lib_fasttext PRIVATE /FIcstdint)
else()
    target_compile_options(lib_fasttext PRIVATE -include cstdint)
endif()
set_source_files_properties(${src_loc}/lang/translate_group_language.cpp
    PROPERTIES INCLUDE_DIRECTORIES "${fasttext_SOURCE_DIR}/src")
