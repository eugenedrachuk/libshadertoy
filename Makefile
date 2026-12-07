ACLANG := $(NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin/clang

libshadertoy.so: src/*.h src/*.c
	$(ACLANG) --target=aarch64-linux-android21 \
				-Wall -Wextra -Werror          \
				-Oz -Wl,--strip-all -fPIC      \
				-shared -o libshadertoy.so     \
				-landroid                      \
				-llog                          \
				-lGLESv3                       \
				-lEGL                          \
				src/*.c
