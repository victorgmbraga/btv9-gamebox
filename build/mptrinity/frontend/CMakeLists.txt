# No lugar do RecompFrontend: o módulo de controles original (recompinput) e uma interface vazia (../src).
set(FRONTEND ${CMAKE_SOURCE_DIR}/lib/RecompFrontend)
set(RT64 ${CMAKE_SOURCE_DIR}/lib/rt64)
set(TABS ${FRONTEND}/recompui/src/config)
add_library(recompui STATIC ${BTV9_DIR}/src/ui.cpp ${BTV9_DIR}/src/video.cpp ${BTV9_DIR}/src/m64p_core.cpp
    ${BTV9_DIR}/src/teste.cpp
    ${TABS}/ui_config_tab_general.cpp ${TABS}/ui_config_tab_graphics.cpp ${TABS}/ui_config_tab_sound.cpp
    ${FRONTEND}/recompui/src/util/steam_deck.cpp)
target_include_directories(recompui PUBLIC
    ${BTV9_DIR}/src ${BTV9_M64P_API}
    ${FRONTEND}/recompui/include ${FRONTEND}/recompui/src ${FRONTEND}/recompui/lib/RmlUi/Include
    ${FRONTEND}/recompinput/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/librecomp/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/N64Recomp/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/ultramodern/include
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty/concurrentqueue
    ${RT64}/include ${RT64}/src ${RT64}/src/contrib ${RT64}/src/contrib/hlslpp/include ${RT64}/src/contrib/nlohmann
    ${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty/miniz ${CMAKE_BINARY_DIR}/lib/N64ModernRuntime/thirdparty/miniz
    ${SDL2_INCLUDE_DIRS} /usr/include/SDL2)
target_compile_options(recompui PRIVATE -Wall -Wno-unknown-pragmas)
_add_subdirectory(${FRONTEND}/recompinput ${CMAKE_BINARY_DIR}/recompinput)
target_include_directories(recompinput PRIVATE ${BTV9_DIR}/src ${RT64}/src/contrib ${RT64}/src/contrib/hlslpp/include
    ${RT64}/src ${RT64}/include /usr/include/SDL2)
target_link_libraries(recompinput PUBLIC recompui)
target_link_libraries(recompui PUBLIC recompinput librecomp ultramodern GLESv2 dl)
