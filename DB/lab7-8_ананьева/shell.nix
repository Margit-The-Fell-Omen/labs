{ pkgs ? import <nixpkgs> { } }:

pkgs.mkShell {
  buildInputs = with pkgs; [
    qt6.qtbase
    cmake
    gcc
    postgresql_16
    pkg-config
  ];

  shellHook = ''
    echo "video_rental Lab 7-8: Qt $(qmake6 -query QT_VERSION)"
    echo "Сборка: cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build -j"
  '';
}
