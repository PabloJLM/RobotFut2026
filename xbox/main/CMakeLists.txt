# El firmware Xbox reusa la logica del robot. Solo cambia la entrada,
# el control Xbox por Bluepad32 en lugar del mando por ESP-NOW.
# main va primero en INCLUDE_DIRS para que su log.h tape al de robot/include.
set(robot ${CMAKE_CURRENT_SOURCE_DIR}/../../robot)

set(srcs
        "main.c"
        "xbox.cpp"
        "${robot}/src/control.cpp"
        "${robot}/src/cancha.cpp"
        "${robot}/src/deriva.cpp"
        "${robot}/src/trim.cpp"
        "${robot}/src/imu_uart.cpp"
        "${robot}/src/salida_robot.cpp")

set(requires "bluepad32" "bluepad32_arduino" "arduino" "btstack")

idf_component_register(SRCS "${srcs}"
                    INCLUDE_DIRS "." "${robot}/include" "${robot}/../mando/lib/protocol"
                    REQUIRES "${requires}")
