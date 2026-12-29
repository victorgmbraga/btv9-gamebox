# No lugar do RT64: só o nome das bibliotecas que o jogo liga. O desenho está em ../src/video.cpp.
file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/vazio.c "typedef int vazio;\n")
add_library(rt64 STATIC ${CMAKE_CURRENT_BINARY_DIR}/vazio.c)
add_library(nfd INTERFACE)
if (BTV9_FILE_TO_C)
    # Compilação cruzada: a ferramenta já compilada para o computador
    add_executable(file_to_c IMPORTED GLOBAL)
    set_target_properties(file_to_c PROPERTIES IMPORTED_LOCATION "${BTV9_FILE_TO_C}")
elseif (NOT TARGET file_to_c)
    # Ferramenta do próprio RT64 (transforma arquivo em vetor C); roda no computador que compila
    add_executable(file_to_c ${CMAKE_SOURCE_DIR}/lib/rt64/src/tools/file_to_c/file_to_c.cpp)
endif()
