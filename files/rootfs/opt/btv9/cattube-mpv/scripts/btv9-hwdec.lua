-- BTV9: o CatTubeLite passa --hwdec=auto-safe, que vale mais que o mpv.conf e não inclui o decodificador do S905X.
-- Sem isto, o vídeo seria decodificado pela CPU.
mp.set_property("hwdec", "v4l2m2m-copy")
