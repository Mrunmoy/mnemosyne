export ARM_CXX=/opt/st/stm32cubeide_2.2.0/plugins/com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.14.3.rel1.linux64_1.0.100.202602081740/tools/bin/arm-none-eabi-g++
export ARM_PREFIX=${ARM_CXX%g++}
export QEMU_ARM=/nix/store/b3y5973cmdf67x82053m46ly2g04d69r-qemu-8.2.7/bin/qemu-system-arm
export QEMU_AARCH64=/nix/store/b3y5973cmdf67x82053m46ly2g04d69r-qemu-8.2.7/bin/qemu-aarch64
export AARCH64_CXX=/nix/store/620wxb05w8yirl55hwq53cd4iz8k41rq-aarch64-unknown-linux-gnu-gcc-wrapper-13.2.0/bin/aarch64-unknown-linux-gnu-g++
export FREERTOS_KERNEL_DIR=/tmp/mnemosyne-freertos-pinned/source
export THREADX_SOURCE_DIR=/home/mrumoy/sandbox/embedded/rtos/threadx
export ZEPHYR_SOURCE_DIR=/home/mrumoy/sandbox/embedded/rtos/zephyr
export CCACHE_DIR=/tmp/mnemosyne-ccache CCACHE_TEMPDIR=/tmp/mnemosyne-ccache-tmp CCACHE_DISABLE=1
export MNEMOSYNE_RUN_TSAN=1 MNEMOSYNE_JOBS=4 ASAN_OPTIONS=detect_leaks=0
export CLANG_FORMAT=/nix/store/fxsp5gsyx1ah1c69my1l7z4pwrcvyxvz-clang-tools-18.1.8/bin/clang-format
