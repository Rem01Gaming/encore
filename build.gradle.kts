import com.android.build.api.dsl.ApplicationExtension
import com.android.build.api.dsl.LibraryExtension

plugins {
    alias(libs.plugins.agp.app) apply false
    alias(libs.plugins.agp.lib) apply false
    alias(libs.plugins.zygoteloader) apply false
}

fun git(vararg args: String): String? = runCatching {
    val out = providers.exec {
        workingDir = rootDir
        commandLine("git", *args)
        isIgnoreExitValue = true
    }
    if (out.result.get().exitValue == 0) out.standardOutput.asText.get().trim().ifEmpty { null } else null
}.getOrNull()

val verName = file("version").readText().trim()
val verCode = git("rev-list", "HEAD", "--count")?.toIntOrNull() ?: 1
val commitHash = git("rev-parse", "--short", "HEAD") ?: "nogit"
val branchName = (git("rev-parse", "--abbrev-ref", "HEAD") ?: "local").replace(Regex("[_/]"), "-")

val androidMinSdkVersion = 29
val androidTargetSdkVersion = 36
val androidCompileSdkVersion = 36
val androidCompileNdkVersion = "30.0.16248370"
val androidCmakeVersion = "3.22.1"

extra.set("verName", verName)
extra.set("verCode", verCode)
extra.set("commitHash", commitHash)
extra.set("branchName", branchName)
extra.set("androidMinSdkVersion", androidMinSdkVersion)
extra.set("androidTargetSdkVersion", androidTargetSdkVersion)
extra.set("androidCompileSdkVersion", androidCompileSdkVersion)
extra.set("androidCompileNdkVersion", androidCompileNdkVersion)
extra.set("androidCmakeVersion", androidCmakeVersion)

tasks.register<Delete>("clean") {
    description = "Clear out build artifacts"
    delete(
        layout.buildDirectory,
        layout.projectDirectory.dir("webui/node_modules"),
        layout.projectDirectory.dir("webui/dist"),
    )
}

subprojects {
    plugins.withId("com.android.library") {
        extensions.configure<LibraryExtension> {
            compileSdk = androidCompileSdkVersion
            ndkVersion = androidCompileNdkVersion
            defaultConfig {
                minSdk = androidMinSdkVersion
            }
        }
    }
    plugins.withId("com.android.application") {
        extensions.configure<ApplicationExtension> {
            compileSdk = androidCompileSdkVersion
            ndkVersion = androidCompileNdkVersion
            defaultConfig {
                minSdk = androidMinSdkVersion
                targetSdk = androidTargetSdkVersion
            }
        }
    }
}
