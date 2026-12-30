# Incluído pelo project() de cada jogo (CMAKE_PROJECT_<nome>_INCLUDE): troca o RT64 (Vulkan) e a
# interface do RecompFrontend (RmlUi sobre Vulkan) por uma camada própria, sem mexer nos arquivos do projeto original.
# O código do jogo continua compilado com os cabeçalhos originais; só as implementações mudam (src/).
set(BTV9_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(BTV9_M64P_API "" CACHE PATH "mupen64plus-core/src/api: cabeçalhos dos plugins de vídeo")
add_compile_definitions(BTV9=1)

macro(add_subdirectory dir)
    if ("${dir}" MATCHES "/lib/rt64$")
        _add_subdirectory("${BTV9_DIR}/rt64" "${CMAKE_BINARY_DIR}/btv9_rt64")
    elseif ("${dir}" MATCHES "/lib/RecompFrontend$")
        _add_subdirectory("${BTV9_DIR}/frontend" "${CMAKE_BINARY_DIR}/btv9_frontend")
    else()
        _add_subdirectory(${dir} ${ARGN})
    endif()
endmacro()

# Arquivos que só servem à interface original ou ao jogo pela internet. Vale para o Mario Party 3 e, no Trinity, também para
# os outros dois jogos, que são compilados pelos próprios projetos.
function(btv9_finish)
    set(jogo ${CMAKE_PROJECT_NAME})
    get_target_property(srcs ${jogo} SOURCES)
    list(FILTER srcs EXCLUDE REGEX "/mario-party-engine/src/launcher_background\\.cpp$|/netplay/room_overlay\\.cpp$|/netplay/menu\\.cpp$")
    if (COMBINED_SOURCE_DIR)
        # Tela inicial (com as páginas e as imagens dela) e atualizações do Trinity: em src/trinity.cpp
        list(FILTER srcs EXCLUDE REGEX "/\\.\\./src/(launcher|update_page|updater|village|controls_page|game_options|install_page)\\.cpp$")
        list(FILTER srcs EXCLUDE REGEX "/(village|village_sky|village_signs|controller_settings|game_options|install_mods)_bytes\\.[ch]$")
        list(APPEND srcs "${BTV9_DIR}/src/trinity.cpp")
        set_source_files_properties("${BTV9_DIR}/src/trinity.cpp" PROPERTIES
            INCLUDE_DIRECTORIES "${COMBINED_SOURCE_DIR}/src;${CMAKE_SOURCE_DIR}/lib/rt64/src/contrib")
    endif()
    set_target_properties(${jogo} PROPERTIES SOURCES "${srcs}")
    # À parte: o Trinity junta os objetos de cada jogo extra e não pode levar estes junto
    add_library(btv9_netplay STATIC "${BTV9_DIR}/src/netplay.cpp")
    target_include_directories(btv9_netplay PRIVATE $<TARGET_PROPERTY:${jogo},INCLUDE_DIRECTORIES>)
    target_link_libraries(${jogo} PRIVATE btv9_netplay recompui)
    # A janela do main.cpp é criada pela camada (GLES, não Vulkan)
    set_property(SOURCE "${CMAKE_SOURCE_DIR}/src/main/main.cpp" APPEND PROPERTY COMPILE_DEFINITIONS SDL_CreateWindow=btv9_create_window)
    # As funções do mupen64plus que o plugin de vídeo procura no executável (dlsym)
    target_link_options(${jogo} PRIVATE -Wl,--export-dynamic-symbol=Config* -Wl,--export-dynamic-symbol=VidExt*
        -Wl,--export-dynamic-symbol=CoreGetAPIVersions)
    # Em ARM64 as contas vetoriais do som (SSE) passam por esta biblioteca, também no código gerado
    target_include_directories(RecompiledFuncs PRIVATE "${CMAKE_SOURCE_DIR}/lib/N64ModernRuntime/thirdparty/sse2neon")
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL btv9_finish)
