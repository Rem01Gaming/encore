plugins {
    alias(libs.plugins.agp.lib)
}

val androidCmakeVersion = rootProject.extra["androidCmakeVersion"] as String

android {
    namespace = "com.rem01gaming.encore.daemon"

    androidResources.enable = false

    buildFeatures {
        buildConfig = false
    }

    externalNativeBuild.cmake {
        path("src/CMakeLists.txt")
        version = androidCmakeVersion
    }

    defaultConfig {
        ndk {
            //noinspection ChromeOsAbiSupport
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }
        externalNativeBuild.cmake {
            arguments += "-DANDROID_STL=c++_static"
        }
    }
}
