#!/bin/bash
# Prepares a GitHub machine with macOS to build, test and pack QtRocket; .github/workflows/package.yml runs it. The
# compiler is Xcode's, CMake and git are there, and Qt comes from the workflow's step "Install Qt".
set -euo pipefail
brew install --quiet ninja
xcodebuild -version
clang --version
cmake --version | head -n 1
