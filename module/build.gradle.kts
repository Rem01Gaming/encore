import org.apache.tools.ant.filters.FixCrLfFilter
import java.security.MessageDigest

plugins {
    alias(libs.plugins.agp.lib)
}

android {
    namespace = "com.rem01gaming.encore.module"
    androidResources.enable = false
}

val verName = rootProject.extra["verName"] as String
val verCode = rootProject.extra["verCode"] as Int
val commitHash = rootProject.extra["commitHash"] as String
val branchName = rootProject.extra["branchName"] as String

android.buildFeatures {
    buildConfig = false
}

val webuiDir = rootProject.layout.projectDirectory.dir("webui")

val webuiInstall = tasks.register<Exec>("webuiInstall") {
    group = "module"
    description = "Installs WebUI dependencies"
    workingDir = webuiDir.asFile
    commandLine("bun", "install")
    inputs.files(webuiDir.file("package.json"), webuiDir.file("bun.lock"))
    outputs.dir(webuiDir.dir("node_modules"))
}

val webuiBuild = tasks.register<Exec>("webuiBuild") {
    group = "module"
    description = "Builds the WebUI into webui/dist"
    dependsOn(webuiInstall)
    workingDir = webuiDir.asFile
    commandLine("bun", "run", "build")
    inputs.dir(webuiDir.dir("src"))
    inputs.dir(webuiDir.dir("public"))
    inputs.files(
        webuiDir.file("index.html"),
        webuiDir.file("vite.config.js"),
        webuiDir.file("jsconfig.json"),
        webuiDir.file("package.json"),
    )
    outputs.dir(webuiDir.dir("dist"))
}

androidComponents.onVariants { variant ->
    val variantLowered = variant.name.lowercase()
    val variantCapped = variantLowered.replaceFirstChar { it.uppercase() }

    val moduleDir = layout.buildDirectory.dir("outputs/module/$variantLowered")
    val releaseCode = "$verCode-$commitHash-$branchName"
    val zipFileName = "encore-$verName-$releaseCode-$variantLowered.zip"

    val prepareModuleFilesTask = tasks.register<Sync>("prepareModuleFiles$variantCapped") {
        group = "module"
        dependsOn(
            ":daemon:strip${variantCapped}DebugSymbols",
            ":zygote:extractOutputs",
            webuiBuild,
        )
        into(moduleDir)
        exclude("**/.placeholder", "**/*.map", ".shellcheckrc")

        from("src") {
            exclude("module.prop", "bin/**", "banner.webp")
            filter<FixCrLfFilter>("eol" to FixCrLfFilter.CrLf.newInstance("lf"))
        }
        from("src") {
            include("module.prop")
            expand(
                "versionName" to "$verName ($releaseCode-$variantLowered)",
                "versionCode" to verCode,
            )
        }
        from("src") {
            include("banner.webp")
        }

        from("src/bin") {
            into("bin")
            rename { it.removeSuffix(".sh") }
            filter<FixCrLfFilter>("eol" to FixCrLfFilter.CrLf.newInstance("lf"))
        }

        from(project(":daemon").tasks.named("strip${variantCapped}DebugSymbols")) {
            include("lib/*/libencored.so")
            eachFile {
                relativePath = RelativePath(true, "libs", relativePath.segments[1], "encored")
            }
            includeEmptyDirs = false
        }

        from(project(":zygote").layout.buildDirectory.dir("payload"))

        from(webuiDir.dir("dist")) { into("webroot") }

        from(rootProject.file("LICENSE"))
        from(rootProject.file("NOTICE.md"))

        val root = moduleDir.get().asFile

        doLast {
            val required = listOf(
                "libs/arm64-v8a/encored",
                "libs/armeabi-v7a/encored",
                "zygisk/arm64-v8a.so",
                "zygisk/armeabi-v7a.so",
                "banner.webp",
                "webroot/index.html",
            )
            required.filterNot { File(root, it).isFile }.takeIf { it.isNotEmpty() }?.let {
                throw GradleException("Missing files in module dir: ${it.joinToString()}")
            }
            if (root.listFiles { f -> f.name.matches(Regex("classes.*\\.dex")) }.isNullOrEmpty() ||
                File(root, "packages").list().isNullOrEmpty()
            ) {
                throw GradleException("Zygisk dex/packages are missing")
            }

            fileTree(root).visit {
                if (isDirectory || file.name.endsWith(".sha256")) return@visit
                val md = MessageDigest.getInstance("SHA-256")
                file.forEachBlock(4096) { bytes, size -> md.update(bytes, 0, size) }
                File(file.path + ".sha256").writeText(md.digest().joinToString("") { "%02x".format(it) } + "\n")
            }
        }
    }

    tasks.register<Zip>("zip$variantCapped") {
        group = "module"
        description = "Builds the flashable zip ($variantLowered)"
        dependsOn(prepareModuleFilesTask)
        archiveFileName.set(zipFileName)
        destinationDirectory.set(layout.buildDirectory.dir("outputs/release"))
        from(moduleDir)

        doLast {
            val file = archiveFile.get().asFile
            logger.lifecycle("Module zip: ${file.absolutePath}")
            System.getenv("GITHUB_OUTPUT")?.let {
                File(it).appendText("zipName=${file.name}\nzipPath=${file.absolutePath}\n")
            }
        }
    }
}
