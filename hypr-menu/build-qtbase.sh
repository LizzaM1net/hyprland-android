#!/bin/sh
# Qt теперь собирается рецептами стека, не отдельным android-qtbase.
#   ./scripts/build.sh ws-egl qtbase qtshadertools qtdeclarative
exec "$(cd "$(dirname "$0")/.." && pwd)/scripts/build.sh" qtbase qtshadertools qtdeclarative "$@"
