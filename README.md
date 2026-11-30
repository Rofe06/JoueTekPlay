# JoueTekPlay

Application standalone (JUCE / C++20) pour le Joué Play.

## Prérequis

- CMake ≥ 3.22
- Un compilateur C++20 (GCC 11+, Clang 14+, MSVC 2022, Xcode 14+)
- Linux : `libasound2-dev libjack-jackd2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libgl1-mesa-dev`

## Build

```sh
git clone --recursive git@github.com:Rofe06/JoueTekPlay.git
cd JoueTekPlay
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel
```

Si le dépôt a été cloné sans `--recursive` : `git submodule update --init --recursive`.

L'exécutable est généré dans `build/JoueTekPlay_artefacts/Release/`.

## Arborescence

| Dossier   | Contenu                                   |
|-----------|-------------------------------------------|
| `src/`    | Code source de l'application              |
| `tests/`  | Tests unitaires                           |
| `tools/`  | Scripts annexes (capture MIDI, analyse…)  |
| `docs/`   | Documentation (protocole, architecture…)  |
| `assets/` | Ressources (banques de sons, images…)     |
| `libs/`   | Dépendances (JUCE en sous-module Git)     |
