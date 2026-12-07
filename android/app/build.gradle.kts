import org.gradle.testing.jacoco.plugins.JacocoTaskExtension

plugins {
    id("com.android.application")
    id("org.jetbrains.kotlin.plugin.compose")
}

// `VERSION` is the one place a version is written. Android compares a whole number, and refuses to
// install over a higher one: 1.1.0 is 10100, so that no minor or patch can ever sort below its elder.
val leafVersion = file("../../VERSION").readText().trim()
val leafVersionCode = leafVersion.split(".").map { it.toInt() }.let { (major, minor, patch) -> major * 10_000 + minor * 100 + patch }

// What signs a release comes from the environment and is never written down here: the key is the one
// every update of the application is checked against, for good, and it lives where the build is run.
val leafKeystore = System.getenv("LEAF_ANDROID_KEYSTORE")

android {
    namespace = "github.pierrickbrd.leaf"
    compileSdk {
        version = release(37) { minorApiLevel = 2 }
    }

    defaultConfig {
        applicationId = "github.pierrickbrd.Leaf"
        // Android 12: the first one that can update an application without asking each time.
        minSdk = 31
        targetSdk = 36
        versionCode = leafVersionCode
        versionName = leafVersion
        manifestPlaceholders["appLabel"] = "Leaf"
    }

    signingConfigs {
        if (leafKeystore != null) {
            create("release") {
                storeFile = file(leafKeystore)
                storePassword = System.getenv("LEAF_ANDROID_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("LEAF_ANDROID_KEY_ALIAS")
                keyPassword = System.getenv("LEAF_ANDROID_KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        debug {
            // Beside the installed application, not over it: a build under test never replaces the one that is read with.
            applicationIdSuffix = ".essai"
            manifestPlaceholders["appLabel"] = "Leaf (essai)"
            // The lines the unit tests reach, written as JaCoCo's XML for SonarCloud to read. Without it the
            // analyser would grade the phone's code against no coverage at all, which reads as 0 %.
            enableUnitTestCoverage = true
        }
        release {
            isMinifyEnabled = true
            // The platform's own rules, which R8 was given none of: what is kept for the system to call (views,
            // enumerations, the entry points of the manifest). Shrinking resources goes with it, and `assembleRelease` is
            // run by the checks, so that a rule that breaks the build breaks it before a release is cut.
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"))
            // Without a key in the environment the build is unsigned, and installs nowhere: a release is only
            // ever made where the key is, and a build that was not signed says so by not installing.
            signingConfig = signingConfigs.findByName("release")
        }
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    testOptions {
        // Robolectric reads the application's own resources, so a test sees the words and the manifest that ship.
        unitTests.isIncludeAndroidResources = true
        // A test lets the JVM's HTTP client speak PATCH, as the phone's does (see `LocalServer`).
        unitTests.all {
            it.jvmArgs("--add-opens=java.base/java.net=ALL-UNNAMED")
            // Robolectric loads the application's classes through its own loader: without this JaCoCo
            // sees none of what a Robolectric test runs, and reports it as untested.
            it.extensions.configure<JacocoTaskExtension> {
                isIncludeNoLocationClasses = true
                excludes = listOf("jdk.internal.*")
            }
        }
    }

    sourceSets {
        // The fonts are the desktop's own files: one copy for both clients.
        getByName("main").assets.directories.add("../../assets/fonts")
    }
}

kotlin {
    compilerOptions {
        allWarningsAsErrors.set(true)
    }
}

dependencies {
    implementation(platform("androidx.compose:compose-bom:2026.12.00"))
    implementation("androidx.compose.material3:material3")
    implementation("androidx.compose.ui:ui")
    implementation("androidx.activity:activity-compose:1.13.0")
    implementation("androidx.lifecycle:lifecycle-runtime-compose:2.10.0")

    // The camera, and the reading of a QR code in pure Java: nothing here needs Google Play.
    implementation("androidx.camera:camera-camera2:1.7.0")
    implementation("androidx.camera:camera-lifecycle:1.7.0")
    implementation("androidx.camera:camera-view:1.7.0")
    implementation("com.google.zxing:core:3.5.4")

    testImplementation("junit:junit:4.13.2")
    // The platform on the JVM, for what needs a Context or a screen: preferences, resources, and the Compose
    // interface itself, counted by JaCoCo like the rest and run by CI without a phone.
    testImplementation("org.robolectric:robolectric:4.18.1")
    testImplementation("androidx.compose.ui:ui-test-junit4")
    debugImplementation("androidx.compose.ui:ui-test-manifest")
    testImplementation("org.json:json:20250517")
}
