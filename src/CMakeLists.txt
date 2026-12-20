idf_component_register(
    SRCS main.c app/init.cpp app/storage.c
         api/input.cpp api/led.c drv/ble.c drv/ble_blink.c drv/led.c lib/crc/crc16_sw.c
         m5u/c_canvas.cpp m5u/c_display_button.cpp m5u/c_font.cpp m5u/c_m5.cpp
         m5u/c_m5u.cpp m5u/c_speaker.cpp m5u/c_touch.cpp m5u/c_utils.cpp m5u/drawing.cpp
    PRIV_REQUIRES bt nvs_flash esp_timer esp_driver_gpio esp_driver_rmt)

find_program(MRBC_EXECUTABLE mrbc REQUIRED)
execute_process(COMMAND "${MRBC_EXECUTABLE}" --version
    RESULT_VARIABLE mrbc_status OUTPUT_VARIABLE mrbc_version ERROR_VARIABLE mrbc_error)
if(NOT mrbc_status EQUAL 0 OR NOT "${mrbc_version}${mrbc_error}" MATCHES "RITE0400")
    message(FATAL_ERROR "Use a host mrbc that reports RITE0400 (see README.md)")
endif()
foreach(slot IN ITEMS slot1 slot2 slot_err)
    set(ruby "${CMAKE_CURRENT_SOURCE_DIR}/rb/${slot}.rb")
    set(header "${CMAKE_CURRENT_BINARY_DIR}/${slot}.h")
    add_custom_command(OUTPUT "${header}"
        COMMAND "${MRBC_EXECUTABLE}" --remove-lv -B${slot} -o "${header}" "${ruby}"
        DEPENDS "${ruby}" "${MRBC_EXECUTABLE}" VERBATIM)
    target_sources(${COMPONENT_LIB} PRIVATE "${header}")
endforeach()
target_include_directories(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
