for i in {1..16}; do 
    echo "Attempt $i"
    if ./gradlew --stop && \
       pkill -f "kotlin-daemon-embeddable" || true && \
       ./gradlew publish \
           -PdeployVersion="2.2.0-ohos-01" \
           -Pversions.kotlin-native="2.2.0-ohos-01" \
           -PkonanVersion="2.2.0-ohos-01" \
           -Pkotlin.native.enabled=false \
           -Pbootstrap.local=false \
           -Dorg.gradle.internal.http.connectionRetryCount=32 \
           -Dkotlin.compiler.execution.strategy=out-of-process \
           --dependency-verification=off; then 
        echo "Success!"
        break
    elif [ $i -eq 16 ]; then 
        echo "Failed after 16 attempts"
        exit 1
    else 
        sleep 1
    fi
done


for i in {1..16}; do 
    echo "Attempt $i"
    if ./gradlew --stop && \
       pkill -f "kotlin-daemon-embeddable" && \
       ./gradlew :kotlin-native:bundle publish \
           -PdeployVersion="2.2.0-ohos-01" \
           -Pversions.kotlin-native="2.2.0-ohos-01" \
           -PkonanVersion="2.2.0-ohos-01" \
           -Pbootstrap.kotlin.version="2.2.0-ohos-01" \
           -Pbootstrap.local.version="2.2.0-ohos-01" \
           -Pkotlin.native.enabled=true \
           -Pbootstrap.local=true \
           -Dorg.gradle.jvmargs="-Xmx6g" \
           -Dorg.gradle.internal.http.connectionRetryCount=32 \
           -Dkotlin.compiler.execution.strategy=out-of-process \
           --dependency-verification=off; then 
        echo "Success!"
        break
    elif [ $i -eq 16 ]; then 
        echo "Failed after 16 attempts"
        exit 1
    else 
        sleep 1
    fi
done
    # --refresh-dependencies \