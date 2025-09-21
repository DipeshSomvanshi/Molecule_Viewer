cmake_minimum_required(VERSION 3.16)
PROJECT(chemfiles-lzma C)

if (POLICY CMP0063)
    # Use of `<LANG>_VISIBILITY_PRESET` in OBJECT libraries
    cmake_policy(SET CMP0063 NEW)
endif()

include(CheckCSourceCompiles)
include(CheckCCompilerFlag)
include(CheckIncludeFile)
include(CheckSymbolExists)
include(CheckTypeSize)
include(TestBigEndian)

CHECK_C_COMPILER_FLAG("-std=gnu99" COMPILER_SUPPORTS_GNU99)
if(COMPILER_SUPPORTS_GNU99)
    set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=gnu99")
else()
    CHECK_C_COMPILER_FLAG("-std=c99" COMPILER_SUPPORTS_C99)
    if(COMPILER_SUPPORTS_C99)
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -std=c99")
    endif()
endif()

check_c_source_compiles(
    "int test (void *restrict x);\nint main (void) {return 0;}"
    HAVE_RESTRICT
)

check_c_source_compiles(
    "typedef struct abc *d;\nint test (d __restrict x);\nint main (void) {return 0;}"
    HAVE___RESTRICT
)

check_c_source_compiles(
    "static inline int test (void) {return 0;}\nint main (void) {return test();}"
    HAVE_INLINE
)

check_c_source_compiles(
    "static __inline int test (void) {return 0;}\nint main (void) {return test();}"
    HAVE___INLINE
)

check_include_file(byteswap.h HAVE_BYTESWAP_H)
check_include_file(inttypes.h HAVE_INTTYPES_H)
check_include_file(limits.h HAVE_LIMITS_H)
check_include_file(memory.h HAVE_MEMORY_H)
check_include_file(strings.h HAVE_STRINGS_H)
check_include_file(string.h HAVE_STRING_H)
check_include_file(sys/sysctl.h HAVE_SYS_SYSCTL_H)

check_include_file(stdbool.h HAVE_STDBOOL_H)
if(NOT HAVE_STDBOOL_H)
    check_type_size(_Bool _BOOL)
endif()

check_c_source_compiles(
  "#include<byteswap.h>\nint main(void){bswap_16(0);return 0;}"
  HAVE_BSWAP_16)
check_c_source_compiles(
  "#include<byteswap.h>\nint main(void){bswap_32(0);return 0;}"
  HAVE_BSWAP_32)
check_c_source_compiles(
  "#include<byteswap.h>\nint main(void){bswap_64(0);return 0;}"
  HAVE_BSWAP_64)

test_big_endian(WORDS_BIGENDIAN)

set(HAVE_CHECK_CRC64 ON)
set(HAVE_CHECK_SHA256 ON)
set(HAVE_SMALL OFF)

set(HAVE_DECODERS ON)
set(HAVE_DECODER_ARM ON)
set(HAVE_DECODER_ARMTHUMB ON)
set(HAVE_DECODER_DELTA ON)
set(HAVE_DECODER_IA64 ON)
set(HAVE_DECODER_LZMA1 ON)
set(HAVE_DECODER_LZMA2 ON)
set(HAVE_DECODER_POWERPC ON)
set(HAVE_DECODER_SPARC ON)
set(HAVE_DECODER_X86 ON)

set(HAVE_DELTA_CODER ON)
set(SIMPLE_ENCODERS ON)
set(SIMPLE_DECODERS ON)

set(HAVE_ENCODERS ON)
set(HAVE_ENCODER_ARM ON)
set(HAVE_ENCODER_ARMTHUMB ON)
set(HAVE_ENCODER_DELTA ON)
set(HAVE_ENCODER_IA64 ON)
set(HAVE_ENCODER_LZMA1 ON)
set(HAVE_ENCODER_LZMA2 ON)
set(HAVE_ENCODER_POWERPC ON)
set(HAVE_ENCODER_SPARC ON)
set(HAVE_ENCODER_X86 ON)

set(HAVE_MF_BT2 ON)
set(HAVE_MF_BT3 ON)
set(HAVE_MF_BT4 ON)
set(HAVE_MF_HC3 ON)
set(HAVE_MF_HC4 ON)

set(ENABLE_THREADS OFF)

check_type_size(int16_t INT16_T)
check_type_size(int32_t INT32_T)
check_type_size(int64_t INT64_T)
check_type_size(intmax_t INTMAX_T)
check_type_size(uint8_t UINT8_T)
check_type_size(uint16_t UINT16_T)
check_type_size(uint32_t UINT32_T)
check_type_size(uint64_t UINT64_T)
check_type_size(uintmax_t UINTMAX_T)

check_type_size("short" SIZE_OF_SHORT)
check_type_size("int" SIZE_OF_INT)
check_type_size("long" SIZE_OF_LONG)
check_type_size("long long" SIZE_OF_LONG_LONG)

check_type_size("unsigned short" SIZE_OF_UNSIGNED_SHORT)
check_type_size("unsigned" SIZE_OF_UNSIGNED)
check_type_size("unsigned long" SIZE_OF_UNSIGNED_LONG)
check_type_size("unsigned long long" SIZE_OF_UNSIGNED_LONG_LONG)
check_type_size("size_t" SIZE_OF_SIZE_T)

check_type_size("__int64" __INT64)
check_type_size("unsigned __int64" UNSIGNED___INT64)

check_type_size(uintptr_t UINTPTR_T)
if(NOT HAVE_UINTPTR_T)
    if("${CMAKE_SIZEOF_VOID_P}" EQUAL 8)
        set(uintptr_t "uint64_t")
    else()
        set(uintptr_t "uint32_t")
    endif()
endif()

configure_file(config.h.in config.h @ONLY)

add_library(chemfiles_lzma OBJECT
    src/common/mythread.h
    src/common/sysdefs.h
    src/common/tuklib_common.h
    src/common/tuklib_config.h
    src/common/tuklib_integer.h
    src/common/tuklib_physmem.c
    src/common/tuklib_physmem.h
    src/liblzma/api/lzma.h
    src/liblzma/api/lzma/base.h
    src/liblzma/api/lzma/bcj.h
    src/liblzma/api/lzma/block.h
    src/liblzma/api/lzma/check.h
    src/liblzma/api/lzma/container.h
    src/liblzma/api/lzma/delta.h
    src/liblzma/api/lzma/filter.h
    src/liblzma/api/lzma/hardware.h
    src/liblzma/api/lzma/index.h
    src/liblzma/api/lzma/index_hash.h
    src/liblzma/api/lzma/lzma12.h
    src/liblzma/api/lzma/stream_flags.h
    src/liblzma/api/lzma/version.h
    src/liblzma/api/lzma/vli.h
    src/liblzma/check/check.c
    src/liblzma/check/check.h
    src/liblzma/check/crc_macros.h
    src/liblzma/common/block_util.c
    src/liblzma/common/common.c
    src/liblzma/common/common.h
    src/liblzma/common/easy_preset.c
    src/liblzma/common/easy_preset.h
    src/liblzma/common/filter_common.c
    src/liblzma/common/filter_common.h
    src/liblzma/common/hardware_physmem.c
    src/liblzma/common/index.c
    src/liblzma/common/index.h
    src/liblzma/common/memcmplen.h
    src/liblzma/common/stream_flags_common.c
    src/liblzma/common/stream_flags_common.h
    src/liblzma/common/string_conversion.c
    src/liblzma/common/vli_size.c
)

if(HAVE_SMALL)
    target_sources(chemfiles_lzma PRIVATE src/liblzma/check/crc32_small.c)
else()
    target_sources(chemfiles_lzma PRIVATE
        src/liblzma/check/crc32_fast.c
        src/liblzma/check/crc32_table.c
        src/liblzma/check/crc32_table_be.h
        src/liblzma/check/crc32_table_le.h
    )
endif()

if(HAVE_CHECK_CRC64)
    if(HAVE_SMALL)
        target_sources(chemfiles_lzma PRIVATE src/liblzma/check/crc64_small.c)
    else()
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/check/crc64_fast.c
            src/liblzma/check/crc64_table.c
            src/liblzma/check/crc64_table_be.h
            src/liblzma/check/crc64_table_le.h
        )
    endif()
endif()

if(HAVE_CHECK_SHA256)
    target_sources(chemfiles_lzma PRIVATE src/liblzma/check/sha256.c)
endif()

if(HAVE_ENCODERS)
    target_sources(chemfiles_lzma PRIVATE
        src/liblzma/common/alone_encoder.c
        src/liblzma/common/block_buffer_encoder.c
        src/liblzma/common/block_buffer_encoder.h
        src/liblzma/common/block_encoder.c
        src/liblzma/common/block_encoder.h
        src/liblzma/common/block_header_encoder.c
        src/liblzma/common/easy_buffer_encoder.c
        src/liblzma/common/easy_encoder.c
        src/liblzma/common/easy_encoder_memusage.c
        src/liblzma/common/filter_buffer_encoder.c
        src/liblzma/common/filter_encoder.c
        src/liblzma/common/filter_encoder.h
        src/liblzma/common/filter_flags_encoder.c
        src/liblzma/common/index_encoder.c
        src/liblzma/common/index_encoder.h
        src/liblzma/common/stream_buffer_encoder.c
        src/liblzma/common/stream_encoder.c
        src/liblzma/common/stream_flags_encoder.c
        src/liblzma/common/vli_encoder.c
    )

    if(ENABLE_THREADS)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/common/stream_encoder_mt.c
        )
    endif()

    if (SIMPLE_ENCODERS)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/simple/simple_encoder.c
            src/liblzma/simple/simple_encoder.h
        )
    endif()

    if(HAVE_ENCODER_LZMA1)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/lzma/lzma_encoder.c
            src/liblzma/lzma/lzma_encoder.h
            src/liblzma/lzma/lzma_encoder_optimum_fast.c
            src/liblzma/lzma/lzma_encoder_optimum_normal.c
            src/liblzma/lzma/lzma_encoder_private.h
            src/liblzma/lzma/fastpos.h
            src/liblzma/lz/lz_encoder.c
            src/liblzma/lz/lz_encoder.h
            src/liblzma/lz/lz_encoder_hash.h
            src/liblzma/lz/lz_encoder_hash_table.h
            src/liblzma/lz/lz_encoder_mf.c
            src/liblzma/rangecoder/price.h
            src/liblzma/rangecoder/price_table.c
            src/liblzma/rangecoder/range_encoder.h
        )

        if(NOT HAVE_SMALL)
            target_sources(chemfiles_lzma PRIVATE src/liblzma/lzma/fastpos_table.c)
        endif()
    endif()

    if(HAVE_ENCODER_LZMA2)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/lzma/lzma2_encoder.c
            src/liblzma/lzma/lzma2_encoder.h
        )
    endif()

    if(HAVE_DELTA_CODER)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/delta/delta_encoder.c
            src/liblzma/delta/delta_encoder.h
        )
    endif()
endif()


if(HAVE_DECODERS)
    target_sources(chemfiles_lzma PRIVATE
        src/liblzma/common/alone_decoder.c
        src/liblzma/common/alone_decoder.h
        src/liblzma/common/auto_decoder.c
        src/liblzma/common/block_buffer_decoder.c
        src/liblzma/common/block_decoder.c
        src/liblzma/common/block_decoder.h
        src/liblzma/common/block_header_decoder.c
        src/liblzma/common/easy_decoder_memusage.c
        src/liblzma/common/file_info.c
        src/liblzma/common/filter_buffer_decoder.c
        src/liblzma/common/filter_decoder.c
        src/liblzma/common/filter_decoder.h
        src/liblzma/common/filter_flags_decoder.c
        src/liblzma/common/index_decoder.c
        src/liblzma/common/index_decoder.h
        src/liblzma/common/index_hash.c
        src/liblzma/common/stream_buffer_decoder.c
        src/liblzma/common/stream_decoder.c
        src/liblzma/common/stream_flags_decoder.c
        src/liblzma/common/stream_decoder.h
        src/liblzma/common/vli_decoder.c
    )

    if(ENABLE_THREADS)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/common/stream_decoder_mt.c
        )
    endif()

    if(SIMPLE_DECODERS)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/simple/simple_decoder.c
            src/liblzma/simple/simple_decoder.h
        )
    endif()

    if(HAVE_DECODER_LZMA1)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/lzma/lzma_decoder.c
            src/liblzma/lzma/lzma_decoder.h
            src/liblzma/rangecoder/range_decoder.h
            src/liblzma/lz/lz_decoder.c
            src/liblzma/lz/lz_decoder.h
        )
    endif()

    if(HAVE_DECODER_LZMA2)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/lzma/lzma2_decoder.c
            src/liblzma/lzma/lzma2_decoder.h
        )
    endif()

    if(HAVE_DECODER_DELTA)
        target_sources(chemfiles_lzma PRIVATE
            src/liblzma/delta/delta_decoder.c
            src/liblzma/delta/delta_decoder.h
        )
    endif()
endif()


if(HAVE_DECODER_LZMA1 OR HAVE_ENCODER_LZMA1)
    target_sources(chemfiles_lzma PRIVATE
        src/liblzma/rangecoder/range_common.h
        src/liblzma/lzma/lzma_encoder_presets.c
        src/liblzma/lzma/lzma_common.h
    )
endif()

if(HAVE_DELTA_CODER)
    target_sources(chemfiles_lzma PRIVATE
        src/liblzma/delta/delta_common.c
        src/liblzma/delta/delta_common.h
        src/liblzma/delta/delta_private.h
    )
endif()

if(SIMPLE_ENCODERS OR SIMPLE_DECODERS)
    target_sources(chemfiles_lzma PRIVATE
        src/liblzma/simple/simple_coder.c
        src/liblzma/simple/simple_coder.h
        src/liblzma/simple/simple_private.h
        src/liblzma/simple/arm.c
        src/liblzma/simple/armthumb.c
        src/liblzma/simple/ia64.c
        src/liblzma/simple/powerpc.c
        src/liblzma/simple/sparc.c
        src/liblzma/simple/x86.c
    )
endif()

set_target_properties(chemfiles_lzma PROPERTIES C_VISIBILITY_PRESET hidden)

target_compile_definitions(chemfiles_lzma PUBLIC HAVE_CONFIG_H)
target_compile_definitions(chemfiles_lzma PUBLIC LZMA_API_STATIC)

target_include_directories(chemfiles_lzma PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/api
)

target_include_directories(chemfiles_lzma PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src/common
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/common
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/check
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/lz
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/rangecoder
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/lzma
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/delta
    ${CMAKE_CURRENT_SOURCE_DIR}/src/liblzma/simple
    ${CMAKE_CURRENT_BINARY_DIR}
)
