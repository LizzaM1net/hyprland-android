# glslang — компилятор GLSL→SPIR-V, Hyprland линкует его (glslang::glslang, glslang::SPIRV). Статически.
build_glslang() {
  cmake_cfg glslang -DBUILD_SHARED_LIBS=OFF -DENABLE_GLSLANG_BINARIES=OFF -DENABLE_OPT=OFF -DENABLE_PCH=OFF \
      -DENABLE_HLSL=OFF -DENABLE_EXTVULKANDEPS=OFF -DENABLE_GLSLANG_JS=OFF -DENABLE_RTTI=ON -DENABLE_EXCEPTIONS=ON \
    && cmake_do glslang
}
