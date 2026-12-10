{
  description = "Mnemosyne C++20 allocator development";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-24.05";
  outputs = { self, nixpkgs }: let
    system = "x86_64-linux";
    pkgs = import nixpkgs { inherit system; };
    python = pkgs.python3.withPackages (p: with p; [ pyelftools pyyaml pykwalify packaging jsonschema ]);
    shell = pkgs.mkShell {
      packages = with pkgs; [ gcc llvmPackages_18.clang llvmPackages_18.clang-tools cmake ninja python
        gcc-arm-embedded qemu shellcheck util-linux dtc gperf pkg-config ];
      ARM_CXX = "${pkgs.gcc-arm-embedded}/bin/arm-none-eabi-g++";
      ARM_PREFIX = "${pkgs.gcc-arm-embedded}/bin/arm-none-eabi-";
      QEMU_ARM = "${pkgs.qemu}/bin/qemu-system-arm";
      QEMU_AARCH64 = "${pkgs.qemu}/bin/qemu-aarch64";
      AARCH64_CXX = "${pkgs.pkgsCross.aarch64-multiplatform.stdenv.cc}/bin/aarch64-unknown-linux-gnu-g++";
      MNEMOSYNE_SANITIZER_CXX = "${pkgs.llvmPackages_18.clang}/bin/clang++";
      CLANGXX = "${pkgs.llvmPackages_18.clang}/bin/clang++";
      CLANG_FORMAT = "${pkgs.llvmPackages_18.clang-tools}/bin/clang-format";
      CLANG_TIDY = "${pkgs.llvmPackages_18.clang-tools}/bin/clang-tidy";
    };
  in { devShells.${system} = { default = shell; ci = shell; }; };
}
