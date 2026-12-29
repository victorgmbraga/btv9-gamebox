#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Ajustes do VitaU2 para o BTV9 (Linux ARM64). Uso: patch.py <pasta VitaU2> <pasta libvita2d>. Cada troca precisa casar uma vez."""
import sys, pathlib
root = pathlib.Path(sys.argv[1])
def sub(path, pairs):
    p = root / path; t = p.read_text()
    for old, new, n in pairs:
        assert t.count(old) == n, (path, old[:60], t.count(old))
        t = t.replace(old, new)
    p.write_text(t)

sub('Cargo.toml', [('[target.armv7-sony-vita-newlibeabihf.dependencies.vitasdk-sys]', '[dependencies.vitasdk-sys]', 1)])
sub('build.rs', [('''    if target != "armv7-sony-vita-newlibeabihf" {
''', '''    if target == "aarch64-unknown-linux-gnu" {
        btv9();
        return;
    }
    if target != "armv7-sony-vita-newlibeabihf" {
''', 1), ('fn main() {', '''/// BTV9: a camada em C fica pronta (`btv9/build-c.sh`); aqui so se liga.
fn btv9() {
    let lib = env::var("BTV9_LIB").expect("BTV9_LIB is not set");
    println!("cargo:rerun-if-env-changed=BTV9_LIB");
    println!("cargo:rustc-link-arg-bin=nfsu2-vita=-L{lib}");
    println!("cargo:rustc-link-arg-bin=nfsu2-vita=-Wl,--no-as-needed,-lbtv9,-rpath,$ORIGIN");
    for call in [
        "open", "sceIoOpen", "sceIoClose", "sceIoRead", "sceIoWrite", "sceIoLseek",
        "sceIoLseek32", "sceIoPread", "sceIoPwrite", "sceIoGetstatByFd", "sceIoChstatByFd",
        "sceIoSyncByFd", "pthread_attr_setstacksize",
    ] {
        println!("cargo:rustc-link-arg-bin=nfsu2-vita=-Wl,--wrap={call}");
    }
}

fn main() {''', 1)])
sub('src/main.rs', [
    ('vitasdk_sys::sceAppMgrLoadExec(path.as_ptr(), ', 'vitasdk_sys::sceAppMgrLoadExec(path.as_ptr().cast(), ', 1),
    ('                draw_text(font, 18, 25, green, 0.66, &format!("{measured_fps:.1} FPS"));\n', '                // BTV9: sem o contador de FPS no canto (volta em "Status lines: Full").\n', 1),
    ('    fn vita2d_swap_buffers();\n    /// The display buffer being drawn', '    fn vita2d_swap_buffers();\n    /// BTV9: trava de 30 quadros/s so com o carro no mundo; menus e garagem livres.\n    fn btv9_lock(on: i32);\n    /// The display buffer being drawn', 1),
    ('            if name_keyboard.is_some() || lan_keyboard.is_some() {\n                vita2d_common_dialog_update();\n            }\n            vita2d_swap_buffers();\n', '            if name_keyboard.is_some() || lan_keyboard.is_some() {\n                vita2d_common_dialog_update();\n            }\n            btv9_lock(0);\n            vita2d_swap_buffers();\n', 1),
    ('            if mark_keyboard.is_some() || cheat_keyboard.is_some() {\n                vita2d_common_dialog_update();\n            }\n            vita2d_swap_buffers();\n', '            if mark_keyboard.is_some() || cheat_keyboard.is_some() {\n                vita2d_common_dialog_update();\n            }\n            btv9_lock(i32::from(!studio));\n            vita2d_swap_buffers();\n', 1),
    ('c"nfsu2-power".as_ptr(),', 'c"nfsu2-power".as_ptr().cast(),', 1),
    ('const _: () = assert!(mem::size_of::<SceImeDialogParam>() == 0xA8);\n', '', 1),
    ('    fn mallinfo() -> MallInfo;', '    #[link_name = "mallinfo2"]\n    fn mallinfo() -> MallInfo;', 1),
])

sub('src/vita_texture_bridge.c', [
    ('#include <vita2d.h>\n', '#include <vita2d.h>\n#include "btv9.h"\n', 1),
    ('        *uid_out = -1;\n        return NULL;\n    }\n    return destination;\n}\n', '        *uid_out = -1;\n        return NULL;\n    }\n    btv9_vertex_heap(destination, size);\n    return destination;\n}\n', 1),
    ('    if (swizzle_ubc_chain(\n', '    btv9_ubc_code(format_code);\n    if (btv9_ubc_chain(\n', 1),
    ('    memcpy(palette_data, palette_rgba, palette_size);\n    if (swizzle_p8_chain(\n', '    btv9_p8_palette(palette_rgba);\n    if (btv9_p8_chain(\n', 1),
])
sub('src/vita_envmap.c', [('#include <vita2d.h>\n', '#include <vita2d.h>\n#include "btv9.h"\n', 1),
    ('    memcpy(data, rgba, ENVMAP_BYTES);\n', '    memcpy(data, rgba, ENVMAP_BYTES);\n    btv9_touch(data);\n', 1)])
sub('src/vita_bloom.c', [('#include <vita2d.h>\n', '#include <vita2d.h>\n#include "btv9.h"\n', 1),
    ('ramp, CONTRAST_RAMP_WORDS * 4u);\n', 'ramp, CONTRAST_RAMP_WORDS * 4u);\n    btv9_touch(words);\n    btv9_touch(words + CONTRAST_GAIN_WORDS);\n', 1)])
v = pathlib.Path(sys.argv[2])  # libvita2d
root = v
# Tres areas temporarias, uma por quadro: a linha do GL ainda le o quadro anterior, e os menus, o carregamento e os filmes do
# VitaU2 (ao contrario do mundo) escrevem sempre do comeco. Sem isto os icones e textos do menu piscam trocados.
sub('libvita2d/source/vita2d.c', [
    ('static void *pool_addr = NULL;\n', 'static void *pool_addr = NULL;\n#define BTV9_POOLS 3u\nstatic void *pool_base = NULL;\nstatic unsigned int pool_turn = 0;\n', 1),
    ('\t\tpool_size,\n\t\tsizeof(void *),\n\t\tSCE_GXM_MEMORY_ATTRIB_READ,\n\t\t&poolUid);\n', '\t\tpool_size * BTV9_POOLS,\n\t\tsizeof(void *),\n\t\tSCE_GXM_MEMORY_ATTRIB_READ,\n\t\t&poolUid);\n\tpool_base = pool_addr;\n', 1),
    ('\tpool_index = 0;\n', '\tpool_index = 0;\n\tpool_turn = (pool_turn + 1) % BTV9_POOLS;\n\tpool_addr = (void *)((uintptr_t)pool_base + (uintptr_t)pool_turn * pool_size);\n', 1),
    ('(void *)((unsigned int)pool_addr + ', '(void *)((uintptr_t)pool_addr + ', 2),
    ('void vita2d_end_drawing()\n{\n', 'extern void btv9_ime_draw(void);\nvoid vita2d_end_drawing()\n{\n\tbtv9_ime_draw();\n', 1),
    ('int vita2d_common_dialog_update()\n', 'static int vita2d_common_dialog_update_vita()\n', 1)])
sub('libvita2d/source/vita2d_texture.c', [('void vita2d_free_texture(vita2d_texture *texture)\n{\n\tif (texture) {\n', 'extern void btv9_texture_drop(const SceGxmTexture *);\nvoid vita2d_free_texture(vita2d_texture *texture)\n{\n\tif (texture) {\n\t\tbtv9_texture_drop(&texture->gxm_tex);\n', 1)])
