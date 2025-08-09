set -ex

version='2.2.0-ohos-03'

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$script_dir/.."

export KONAN_DATA_DIR=/Volumes/disk/cache/konan-temp
export GRADLE_USER_HOME=/Volumes/disk/cache/gradle-temp

export JDK_18=$(/usr/libexec/java_home -v 1.8)
export JDK_17_0=$(/usr/libexec/java_home -v 17)
export JDK_21=$(/usr/libexec/java_home -v 21)
# pkill -f "kotlin-daemon-embeddable" || true
# ./gradlew --stop

./gradlew publish \
    -PdeployVersion=$version \
    -Pversions.kotlin-native=$version \
    -PkonanVersion=$version \
    -Pkotlin.native.enabled=false \
    -Pbootstrap.local=false \
    --dependency-verification=off


# pkill -f "kotlin-daemon-embeddable" || true
# ./gradlew --stop

./gradlew :kotlin-native:bundle publish \
    -PdeployVersion=$version \
    -Pversions.kotlin-native=$version \
    -PkonanVersion=$version \
    -Pbootstrap.kotlin.version="$version" \
    -Pbootstrap.local.version="$version" \
    -Pkotlin.native.enabled=true \
    -Pbootstrap.local=true \
    --dependency-verification=off
