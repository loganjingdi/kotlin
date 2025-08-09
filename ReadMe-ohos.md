# 鸿蒙适配

本项目拓展2.2版本kotlin native以支持鸿蒙真机，**当前尚未经过生产环境测试**，实现仅供参考。

## 版本构建

### 构建 llvm

[![Build OH LLVM 19](https://github.com/linhandev/kotlin/actions/workflows/build-llvm.yaml/badge.svg)](https://github.com/linhandev/kotlin/actions/workflows/build-llvm.yaml)

2.2版本Kotlin/Native使用[llvm 19.1.4](https://github.com/Kotlin/llvm-project/blob/kotlin/llvm-19-apple/cmake/Modules/LLVMVersion.cmake)生成二进制产物。本项目使用[19.1.7](https://gitee.com/openharmony/third_party_llvm-project/blob/llvm-19.1.7/cmake/Modules/LLVMVersion.cmake)版本llvm打包鸿蒙二进制，llvm代码来自 [https://gitee.com/openharmony/third_party_llvm-project/tree/llvm-19.1.7](https://gitee.com/openharmony/third_party_llvm-project/tree/llvm-19.1.7)。

为避免环境问题影响构建我们提供了用于打包llvm的[GitHub Action脚本](https://github.com/linhandev/kotlin/blob/2.2.0-ohos/.github/workflows/build-llvm.yml)。其中大部分构建工作在Linux Docker中执行，只有在Mac上运行的二进制需要在Mac上构建。Github Action提供的runner单次构建最多运行6h不够在Linux上完成llvm构建，因此您需要按照[文档](https://docs.github.com/en/actions/how-tos/manage-runners/self-hosted-runners/add-runners)在项目中添加一个Linux的self hosted runner。实际的构建会在docker中执行，linux执行机上需要安装并启动docker，action脚本中会配置构建所需的环境

### 构建 Kotlin

[![Build Kotlin](https://github.com/linhandev/kotlin/actions/workflows/build-kn.yaml/badge.svg)](https://github.com/linhandev/kotlin/actions/workflows/build-kn.yaml)

构建Kotlin过程中本项目对环境的要求和上游社区一致，主要需要注意的是java和xcode版本

- kotlin构建过程中会使用[Gradle toolchains](https://docs.gradle.org/current/userguide/toolchains.html)功能下载 Temurin 版本 Java，不过在 mac arm上不能自动下载21版本，需要手动安装 `brew install temurin@21`。如果您在构建过程中经常遇到 `e: Daemon compilation failed: Could not connect to Kotlin compile daemon` 报错，这可能与您使用的java发行版有关，您可以在报错上面几行找到 `[KOTLIN] Kotlin compilation 'jdkHome' argument:` 确定kotlin编译在使用的jdk，删除该jdk，让gradle自己下载需要的 Temurin 版本
- 使用 Xcode 16+ 版本。您可以从 [https://xcodereleases.com](https://xcodereleases.com) 搜索下载最新发布版本 Xcode，并通过 `sudo xcode-select -s /path/to/Xcode.app` 命令指定构建过程中使用的xcode

技巧：
- 修改 `kotlin-native/build-tools/src/main/kotlin/org/jetbrains/kotlin/konan/target/EnabledTargets.kt` 可以只出只支持鸿蒙的Kotlin版本加快构建。使用这种Kotlin版本的项目中只能声明打包鸿蒙产物，否则构建会失败。
  ```kotlin
  fun enabledTargets(platformManager: PlatformManager) = listOf(KonanTarget.OHOS_ARM64) // 单出鸿蒙
  ```

您可以使用[Github Action](https://github.com/linhandev/kotlin/blob/2.2.0-ohos/.github/workflows/build-kn.yaml)构建Kotlin，因Github提供的mac x64 runner操作系统版本过老装不上xcode 16，如果要构建mac x64的产物需要您添加self hosted runner。

构建命令

```shell
version='2.2.0-ohos-03'

export KONAN_DATA_DIR=/Volumes/disk/cache/konan-flaky
export GRADLE_USER_HOME=/Volumes/disk/cache/gradle-flaky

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
```

发布产物在 [build/repo](./build/repo) 目录下

## 在线发布

通过在线方式使用本项目需要发布两部分产物：`build/repo` 目录下的maven仓库和llvm。最简单的发布方式需要一个域名和一台运行nginx的服务器。

服务器搭建以debian为例，为了让Konan下载依赖时可以按照nginx配置进行重定向需要提供https网址，因此需要一个域名指向当前服务器

```shell
sudo apt update
sudo apt upgrade -y

sudo apt install nginx -y
sudo systemctl start nginx
sudo systemctl enable nginx
sudo systemctl status nginx
sudo ufw allow 'Nginx Full'

sudo mkdir -p /var/www/artifact # llvm相关产物
sudo mkdir -p /var/www/maven # maven仓库

sudo apt install certbot python3-certbot-nginx -y
sudo certbot --nginx --register-unsafely-without-email # 按照命令行提示配置https
```

参考nginx配置，主要功能为
1. 在 http://urdomainnamne.com/maven/ 托管 /var/www/maven 下的 maven 仓库
2. 在 http://urdomainnamne.com/download/ 托管 /var/www/artifact 下的 llvm 产物，本项目只需提供少量几个产物，其他产物重定向到上游JB cdk进行下载

https相关配置由letsencrypt Certbot自动生成和管理

```
server {
  access_log /var/log/nginx/access.log;
	root /var/www/html;
	index index.html index.htm index.nginx-debian.html;
  server_name kotlinnativeohos.online www.kotlinnativeohos.online;

	location / {
		try_files $uri $uri/ =404;
	}

  location /download/ {
    alias /var/www/artifact/;  # path to llvm artifacts
    try_files $uri $uri/ @cdn_redirect; # if the artifact is not found on our sever, redirect to upstream jetbrains cdn
  }
  
  location @cdn_redirect {
      rewrite ^/download/(.*)$ https://download-cdn.jetbrains.com/kotlin/native/$1 permanent;
  }
	
  location /maven/ {
    alias /var/www/maven/;  # path to maven repository
    try_files $uri $uri/ =404;
  }

  listen [::]:443 ssl ipv6only=on; # managed by Certbot
  listen 443 ssl; # managed by Certbot
  ssl_certificate /etc/letsencrypt/live/kotlinnativeohos.online/fullchain.pem; # managed by Certbot
  ssl_certificate_key /etc/letsencrypt/live/kotlinnativeohos.online/privkey.pem; # managed by Certbot
  include /etc/letsencrypt/options-ssl-nginx.conf; # managed by Certbot
  ssl_dhparam /etc/letsencrypt/ssl-dhparams.pem; # managed by Certbot
}

server {
  if ($host = kotlinnativeohos.online) {
      return 301 https://$host$request_uri;
  } # managed by Certbot

  listen 80 default_server;
  listen [::]:80 default_server;
  server_name kotlinnativeohos.online www.kotlinnativeohos.online;
  return 404; # managed by Certbot
}
```

配置完成后检查配置格式并重启

```shell
sudo nginx -t
sudo systemctl reload nginx
sudo systemctl restart nginx
```

上传 maven 产物

```shell
rsync -avz --delete ./build/repo/ root@kotlinnativeohos.online:/var/www/maven
```

上传llvm相关产物，包含llvm 19和ohos sysroot。konan的依赖会被直接解压到 `$KONAN_DATA_DIR/dependencies` 下（不会给解压出来的文件产物创建一个文件夹放进去），因此需要压缩一个和压缩包同名的目录。sysroot当前需要使用 5.0.11.110 command line tools中（或对应DevecoStudio中）的版本，路径在 `command-line-tools-5.0.11.110/sdk/default/openharmony/native/sysroot`

```shell
tar -czf llvm-19.1.7-aarch64-macos-ohos-2.tar.gz llvm-19.1.7-aarch64-macos-ohos-2
tar -czf sysroot-ohos-aarch64-5.0.11.110.tar.gz sysroot-ohos-aarch64-5.0.11.110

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

2. 切换kotlin版本，当前本项目最新版本为 2.2.0-ohos-02
