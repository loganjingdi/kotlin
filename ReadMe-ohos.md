# 鸿蒙适配

本项目拓展2.2版本kotlin native以支持鸿蒙真机，**当前尚未经过生产环境测试**，实现仅供参考。

## 版本构建

### 构建 llvm

[![Build OH LLVM 19](https://github.com/linhandev/kotlin/actions/workflows/build-llvm.yml/badge.svg)](https://github.com/linhandev/kotlin/actions/workflows/build-llvm.yml)

2.2版本Kotlin/Native使用[llvm 19.1.4](https://github.com/Kotlin/llvm-project/blob/kotlin/llvm-19-apple/cmake/Modules/LLVMVersion.cmake)生成二进制产物。本项目使用19.1.7版本llvm打包鸿蒙二进制，llvm代码来自 [https://gitee.com/openharmony/third_party_llvm-project/tree/llvm-19.1.7](https://gitee.com/openharmony/third_party_llvm-project/tree/llvm-19.1.7)。

为避免环境问题影响构建我们提供了用于打包llvm的[GitHub Action脚本](https://github.com/linhandev/kotlin/blob/2.2.0-ohos/.github/workflows/build-llvm.yml)。其中大部分构建工作在Linux环境中执行，只有需要在Mac上运行的产物需要在Mac上构建。Github Action提供的runner单次构建最多运行6h不够在Linux上完成llvm构建，因此您需要按照[文档](https://docs.github.com/en/actions/how-tos/manage-runners/self-hosted-runners/add-runners)在项目中添加一个Linux的self hosted runner。实际的构建会在docker中执行，linux执行机上需要安装并启动docker，action脚本会配置构建所需的环境，不需要在您的Linux机器上进行其他环境配置。

### 构建 Kotlin

[![Build Kotlin](https://github.com/linhandev/kotlin/actions/workflows/build-kn.yaml/badge.svg)](https://github.com/linhandev/kotlin/actions/workflows/build-kn.yaml)

构建Kotlin过程中本项目对环境的要求和上游社区一致，主要需要注意的是java和xcode版本

- 在arm架构m系列芯片的mac上需要支持aarch64架构的java才能使用cinterop相关功能，推荐使用zulu版本 `brew install zulu@21 zulu@8`
- 使用 Xcode 16+ 版本。您可以从 [https://xcodereleases.com](https://xcodereleases.com) 下载最新版本 Xcode，并通过 `sudo xcode-select -s /path/to/Xcode.app` 命令指定构建过程中使用的xcode

技巧：
- 修改 `kotlin-native/build-tools/src/main/kotlin/org/jetbrains/kotlin/konan/target/EnabledTargets.kt` 可以只出只支持鸿蒙的Kotlin版本加快构建。使用这种Kotlin版本的项目中只能声明打包鸿蒙产物，否则构建会失败。
  ```kotlin
  fun enabledTargets(platformManager: PlatformManager) = listOf(KonanTarget.OHOS_ARM64) // 单出鸿蒙
  ```

您可以使用[Github Action](https://github.com/linhandev/kotlin/blob/2.2.0-ohos/.github/workflows/build-kn.yaml)构建Kotlin，因Github提供的 x64 runner操作系统版本过老不支持xcode 16，如果要构建mac x64的产物需要您添加self hosted runner。

构建命令

```shell
./gradlew --stop
pkill -f "kotlin-daemon-embeddable" || true

./gradlew publish \
    -PdeployVersion="2.2.0-ohos-01" \
    -Pversions.kotlin-native="2.2.0-ohos-01" \
    -PkonanVersion="2.2.0-ohos-01" \
    -Pkotlin.native.enabled=false \
    -Pbootstrap.local=false \
    -Dkotlin.compiler.execution.strategy=out-of-process \
    -Dorg.gradle.internal.http.connectionRetryCount=32 \
    --dependency-verification=off


./gradlew --stop
pkill -f "kotlin-daemon-embeddable" || true

./gradlew :kotlin-native:bundle publish \
    -PdeployVersion="2.2.0-ohos-01" \
    -Pversions.kotlin-native="2.2.0-ohos-01" \
    -PkonanVersion="2.2.0-ohos-01" \
    -Pbootstrap.kotlin.version="2.2.0-ohos-01" \
    -Pbootstrap.local.version="2.2.0-ohos-01" \
    -Pkotlin.native.enabled=true \
    -Pbootstrap.local=true \
    -Dkotlin.compiler.execution.strategy=out-of-process \
    -Dorg.gradle.internal.http.connectionRetryCount=32 \
    --dependency-verification=off \
    --refresh-dependencies
```

编译命令中加入了一些提高编译稳定性但是会拖慢编译速度的选项，您可以尝试删除这些选项进行编译，如果编译比较稳定就不使用这些选项
- `-Dkotlin.compiler.execution.strategy=out-of-process` 指定使用最慢但是最稳定的[kotlin编译模式](https://kotlinlang.org/docs/gradle-compilation-and-caches.html#defining-kotlin-compiler-execution-strategy)
- `--refresh-dependencies`在运行kotlin-native构建部分之前刷新依赖，防止被污染的依赖影响构建

发布产物在 [build/repo](./build/repo) 目录下

## 在线发布

```shell
rsync -avz --delete ./build/repo/ root@kotlinnativeohos.online:/var/www/maven
```

此外在线发布的产物还包括llvm和ohos sysroot，这两个产物是本项目的依赖，从本项目出包不需要重新发布这两个。konan的依赖会被直接解压到 `$KONAN_DATA_DIR/dependencies` 下（不会给解压出来的文件产物创建一个文件夹放进去），因此需要压缩一个和压缩包同名的目录。sysroot当前需要使用5.0.11.110 command line tools中（或对应DevecoStudio中）的版本，路径在 `command-line-tools-5.0.11.110/sdk/default/openharmony/native/sysroot`

```shell
tar -czvf llvm-19.1.7-aarch64-macos-ohos-2.tar.gz llvm-19.1.7-aarch64-macos-ohos-2
tar -czvf sysroot-ohos-aarch64-5.0.11.110.tar.gz sysroot-ohos-aarch64-5.0.11.110

scp llvm-19.1.7-aarch64-macos-ohos-2.tar.gz  root@kotlinnativeohos.online:/var/www/artifact/
scp sysroot-ohos-aarch64-5.0.11.110.tar.gz  root@kotlinnativeohos.online:/var/www/artifact/
```

## 使用 2.2.0-ohos 版本 

1. 在原来项目中指定maven仓的地方添加

```shell
maven("https://kotlinnativeohos.online/maven")
```

> *注意这个maven仓库仅用于临时传递产物，随时有可能下线。这个仓库中的产物只经过极其有限的测试不能用于生产*

如果使用本项目在本地出包后想使用本地版本，将maven仓库uri指向本项目的 `build/repo` 目录

2. 切换kotlin版本到 2.2.0-ohos-01
