#!/usr/bin/env bash
version='2.2.0-ohos-03'

script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
project_root=$(realpath "$script_dir/..")
cd $project_root

export KONAN_DATA_DIR=$project_root/build/cache/konan
export GRADLE_USER_HOME=$project_root/build/cache/gradle
unset JAVA_HOME

./gradlew --stop
./gradlew publish \
    -PdeployVersion=$version \
    -Pversions.kotlin-native=$version \
    -PkonanVersion=$version \
    -Pkotlin.native.enabled=false \
    -Pbootstrap.local=false \
    --dependency-verification=off


./gradlew --stop
./gradlew :kotlin-native:bundle publish \
    -PdeployVersion=$version \
    -Pversions.kotlin-native=$version \
    -PkonanVersion=$version \
    -Pbootstrap.kotlin.version=$version \
    -Pbootstrap.local.version=$version \
    -Pkotlin.native.enabled=true \
    -Pbootstrap.local=true \
    --dependency-verification=off
