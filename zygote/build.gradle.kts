plugins {
    alias(libs.plugins.agp.app)
    alias(libs.plugins.zygoteloader)
}

android {
    namespace = "com.rem01gaming.encore"

    buildFeatures.aidl = true

    defaultConfig {
        applicationId = "com.rem01gaming.encore.zygisk"
        versionCode = 1
        versionName = "1.0"

        ndk {
            //noinspection ChromeOsAbiSupport
            abiFilters += listOf("arm64-v8a", "armeabi-v7a")
        }
    }

    buildTypes {
        release {
            isMinifyEnabled = false
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_11
        targetCompatibility = JavaVersion.VERSION_11
    }
}

zygisk {
    // "android" is ZygoteLoader.PACKAGE_SYSTEM_SERVER: inject into system_server
    packages("android")

    // To make zygote loader happy
    id = "encore"
    name = "Encore Tweaks"
    author = "Rem01Gaming"
    description = "Please Work"
    entrypoint = "com.rem01gaming.encore.ZygoteEntry"
    archiveName = "EncoreTweaks-Zygisk-${android.defaultConfig.versionName}"
    isAddVariantToArchiveName = false
}

tasks.register<Sync>("extractOutputs") {
    group = "build"
    description = "Collects the Zygisk payload into build/payload"

    dependsOn("mergeMagiskRelease")

    from(layout.buildDirectory.dir("intermediates/merged_magisk/release")) {
        include("zygisk/*.so")
        include("classes*.dex")
        include("packages/*")
    }
    into(layout.buildDirectory.dir("payload"))
}
