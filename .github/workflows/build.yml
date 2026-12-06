name: Build Ryvenway Samples (Windows)

on:
  push:
    branches: [ main ]
  pull_request:
  workflow_dispatch:

jobs:
  build-windows:
    runs-on: windows-latest

    steps:
      - name: Recuperer le code
        uses: actions/checkout@v4

      - name: Recuperer JUCE
        run: git clone --depth 1 https://github.com/juce-framework/JUCE.git JUCE

      - name: Configurer CMake
        run: cmake -B build -A x64 -DRYV_BUILD_TESTS=ON

      - name: Compiler en Release
        run: cmake --build build --config Release --parallel

      - name: Lancer les tests
        shell: pwsh
        run: |
          $t = "build/RyvenwaySamplesTests_artefacts/Release/RyvenwaySamplesTests.exe"
          if (Test-Path $t) { & $t; exit $LASTEXITCODE } else { Write-Host "Tests.cpp absent : tests ignores" }

      - name: Publier l'application
        uses: actions/upload-artifact@v4
        with:
          name: RyvenwaySamples-Windows
          path: build/RyvenwaySamples_artefacts/Release/
          if-no-files-found: error
