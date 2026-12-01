file(GLOB srcs "*.cpp")
list(APPEND srcs "main.c")

set(requires "bluepad32" "bluepad32_arduino" "arduino" "btstack")

# protocol.h es el mismo del mando, se usa desde ahi
idf_component_register(SRCS ${srcs}
                    INCLUDE_DIRS "." "../../mando/lib/protocol"
                    REQUIRES ${requires})
