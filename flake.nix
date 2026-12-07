{
  description = "Mnemosyne C++20 allocator development";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-24.05";
  outputs = { self, nixpkgs }: {
    devShells.x86_64-linux.default = let pkgs = import nixpkgs { system = "x86_64-linux"; }; in pkgs.mkShell {
      packages = with pkgs; [ gcc clang cmake ninja python3 gcc-arm-embedded qemu ];
    };
  };
}
