include(FetchContent)
FetchContent_Declare(libopencm3
  GIT_REPOSITORY https://github.com/libopencm3/libopencm3
  GIT_TAG master
)
FetchContent_MakeAvailable(libopencm3)
FetchContent_GetProperties(libopencm3)

# create a target to build libopencm3 -- only for the target we need
add_custom_target(libopencm3 make TARGETS=stm32/g4 WORKING_DIRECTORY ${libopencm3_SOURCE_DIR})

# Create a specific CPU target with the appropriate options etc
add_library(stm32g474 STATIC IMPORTED)
set_property(TARGET stm32g474 PROPERTY INTERFACE_INCLUDE_DIRECTORIES ${libopencm3_SOURCE_DIR}/include)
set_property(TARGET stm32g474 PROPERTY IMPORTED_LOCATION ${libopencm3_SOURCE_DIR}/lib/libopencm3_stm32g4.a)
add_dependencies(stm32g474 libopencm3)
target_link_directories(stm32g474 INTERFACE ${libopencm3_SOURCE_DIR}/lib)

target_compile_definitions(stm32g474 INTERFACE -DSTM32G4)

set(COMPILE_OPTIONS 
  --static
  -nostartfiles
  -fno-common
  -mcpu=cortex-m4
  -mthumb
  -mfloat-abi=hard
  -mfpu=fpv4-sp-d16
)
target_compile_options(stm32g474 INTERFACE ${COMPILE_OPTIONS})
target_link_options(stm32g474 INTERFACE ${COMPILE_OPTIONS})


function(stm32_add_flash_targets TARGET)
    add_custom_target(flash
      bash -c "openocd -f /usr/share/openocd/scripts/interface/stlink.cfg \
                -f /usr/share/openocd/scripts/target/stm32g4x.cfg \
                -c 'reset_config none; program ${TARGET}.elf verify reset exit'"
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS ${TARGET}
      VERBATIM
    )
endfunction()

function(stm32_add_gdb_server_targets TARGET)
  add_custom_target(gdbserver
      bash -c "openocd -f /usr/share/openocd/scripts/interface/stlink.cfg \
                -f /usr/share/openocd/scripts/target/stm32g4x.cfg \
                -c 'reset_config none'"
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      DEPENDS flash
      VERBATIM
    )
endfunction()

function(stm32_add_gdb_client_targets TARGET)
  add_custom_target(gdbclient
COMMAND gdb-multiarch -ex "file $<TARGET_FILE:${TARGET}>" -ex "target extended-remote :3333" -ex "monitor rtt setup 0x20000000 0x18000 \"SEGGER RTT\"" -ex "monitor rtt start" -ex "monitor rtt server start 60000 0" -ex "echo \"Use \"\$telnet localhost 60000\" to connect \""
      WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
      VERBATIM
    )
endfunction()
