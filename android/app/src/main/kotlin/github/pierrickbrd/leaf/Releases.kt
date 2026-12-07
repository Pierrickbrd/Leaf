package github.pierrickbrd.leaf

import android.app.PendingIntent
import android.content.Context
import android.content.Intent
import android.content.pm.PackageInstaller
import androidx.core.net.toUri
import android.provider.Settings
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.File
import java.net.HttpURLConnection
import java.security.MessageDigest

/**
 * Whether a later release of the application is out, and installing it; and whether the server is behind this
 * application. Asked once a run, when the application is ready — the profile seated — and only if the switch of the
 * settings allows asking GitHub, ticked until it is not.
 *
 * The latest release's address is asked, not the API: GitHub answers it with a redirect to the release's tag, which
 * names the version, and counts nothing against anyone. The APK and the release's `SHA256SUMS` are then taken from
 * beside it; a file that is not the one the release lists is never handed to the installer.
 */
object Releases {
    /** Where the releases are asked for: GitHub's, and a server of the machine's own in a test. */
    internal var origin = "https://github.com"
    private val latestUrl get() = "$origin/Pierrickbrd/Leaf/releases/latest"
    private val tags get() = "$origin/Pierrickbrd/Leaf/releases/tag/"
    /** More than this is not Leaf's APK: the download stops there rather than fill the phone. */
    private const val APK_LIMIT = 300L * 1024 * 1024
    private const val SUMS_LIMIT = 64 * 1024

    var newer by mutableStateOf<String?>(null)
        private set
    var busy by mutableStateOf(false)
        private set
    var trouble by mutableStateOf<String?>(null)
        private set
    /** The release the server says it is, once asked; a server older than this application by a minor release is [behind]. */
    var server by mutableStateOf<String?>(null)
        private set
    var checking by mutableStateOf(true)
        private set

    val behind: Boolean get() = server?.let { Versions.behind(it, BuildConfig.VERSION_NAME) } == true

    private var asked = false
    private var release: String? = null
    private var kept: android.content.SharedPreferences? = null

    /** A run begun again, for a test: the singleton keeps nothing from the one before. */
    internal fun reset() {
        newer = null; busy = false; trouble = null; server = null; checking = true
        asked = false; release = null; kept = null
    }

    /** Reads the switch from the phone's own preferences; a test never calls it, so never reads a developer's choice. */
    fun keep(context: Context) {
        if (kept != null) return
        kept = context.applicationContext.getSharedPreferences("updates", Context.MODE_PRIVATE).also { checking = it.getBoolean("check", true) }
    }

    fun check(on: Boolean) {
        if (on == checking) return
        checking = on
        kept?.edit()?.putBoolean("check", on)?.apply()
        // Switched off, what was said of a later release is not a thing this run goes on saying.
        if (!on) { newer = null; release = null; asked = false }
    }

    fun heardServer(version: String?) { server = version }

    /** Once a run: the redirect of the latest release. No network, no release, no redirect: nothing offered, nothing said. */
    suspend fun ask() {
        if (asked || !checking) return
        asked = true
        // Asked from a screen that may be left before the answer: a question stopped half-way was not asked.
        val location: String? = try {
            withContext(Dispatchers.IO) { latest() }
        } catch (e: kotlinx.coroutines.CancellationException) { asked = false; throw e }
        if (location == null) return
        val version = Versions.of(location) ?: return
        // Switched off while the answer was on its way: it is not said.
        if (!checking || !Versions.newer(version, BuildConfig.VERSION_NAME)) return
        newer = version
        release = location
    }

    private fun latest(): String? = try {
        reach(latestUrl, 8_000, 8_000) { c ->
            c.instanceFollowRedirects = false
            // Only a release of this project: the address is handed on to the downloader, which must never be led elsewhere.
            if (c.responseCode in 300..399) c.getHeaderField("Location")?.let { java.net.URI(latestUrl).resolve(it).toString() }?.takeIf { it.startsWith(tags) } else null
        }
    } catch (_: Exception) { null }

    /**
     * One request to GitHub, let go of when it is done whatever it did: the streams of a download were closed and
     * the connection was not, but on an error (7 December 2026).
     */
    private fun <T> reach(url: String, connectMs: Int, readMs: Int, read: (HttpURLConnection) -> T): T {
        val c = Pinning.open(url)
        try {
            c.connectTimeout = connectMs
            c.readTimeout = readMs
            c.setRequestProperty("User-Agent", "leaf-android/${BuildConfig.VERSION_NAME}")
            return read(c)
        } finally { c.disconnect() }
    }

    /**
     * Downloads the APK of the later release, checks it against the release's sums, and hands it to the system's
     * installer, which asks the person once. Android asks first that this application be allowed to install
     * applications; that is said, the settings of it are opened, and nothing is downloaded until it is allowed.
     */
    suspend fun install(context: Context) {
        val version = newer ?: return
        val where = release ?: return
        if (busy) return
        if (!context.packageManager.canRequestPackageInstalls()) {
            trouble = Words.UPDATE_ALLOW
            context.startActivity(
                Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, "package:${context.packageName}".toUri()).addFlags(Intent.FLAG_ACTIVITY_NEW_TASK),
            )
            return
        }
        busy = true
        trouble = null
        try {
            val apk = withContext(Dispatchers.IO) { fetch(context, version, where) }
            if (apk == null) { trouble = Words.UPDATE_UNVERIFIED; return }
            // Handed to the installer, which has its own copy once written: this one is no longer wanted in the cache.
            withContext(Dispatchers.IO) { try { hand(context, apk) } finally { apk.delete() } }
        } catch (e: kotlinx.coroutines.CancellationException) {
            // The settings were left while it downloaded: the work is stopped, and that is not a failure to say.
            throw e
        } catch (e: Exception) {
            trouble = Words.updateFailed(e.message ?: e.javaClass.simpleName)
        } finally { busy = false }
    }

    /** `…/releases/tag/v1.1.0` → `…/releases/download/v1.1.0/<file>`. */
    fun filesOf(release: String): String = release.replace("/releases/tag/", "/releases/download/").trimEnd('/') + "/"

    /** The APK in the cache, or nothing when the release does not list it or lists another: it is then never written where it could be run. */
    private fun fetch(context: Context, version: String, where: String): File? {
        val files = filesOf(where)
        val name = Versions.apk(version)
        val sums = open(files + "SHA256SUMS") { it.readUpTo(SUMS_LIMIT).toString(Charsets.UTF_8) }
        val expected = Versions.digestFor(sums, name) ?: return null
        val folder = File(context.cacheDir, "leaf-update").also { it.deleteRecursively(); it.mkdirs() }
        val target = File(folder, name)
        val sum = MessageDigest.getInstance("SHA-256")
        val whole = open(files + name) { input ->
            target.outputStream().use { out ->
                val buffer = ByteArray(64 * 1024)
                var size = 0L
                while (true) {
                    val n = input.read(buffer)
                    if (n < 0) break
                    size += n
                    if (size > APK_LIMIT) return@open false
                    sum.update(buffer, 0, n)
                    out.write(buffer, 0, n)
                }
                true
            }
        }
        if (!whole) { target.delete(); return null }
        val got = sum.digest().joinToString("") { "%02x".format(it) }
        if (got != expected) { target.delete(); return null }
        return target
    }

    /** What a file of the release says, read by [read] from its body; GitHub hands it out from another host, https to https, which the platform follows. */
    private fun <T> open(url: String, read: (java.io.InputStream) -> T): T = reach(url, 15_000, 30_000) { c ->
        if (c.responseCode != 200) throw java.io.IOException("HTTP ${c.responseCode}")
        c.inputStream.use(read)
    }

    private fun hand(context: Context, apk: File) {
        val installer = context.packageManager.packageInstaller
        val params = PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL)
            .apply { setRequireUserAction(PackageInstaller.SessionParams.USER_ACTION_NOT_REQUIRED) }
        val id = installer.createSession(params)
        try {
            installer.openSession(id).use { session ->
                apk.inputStream().use { input -> session.openWrite("leaf.apk", 0, apk.length()).use { out -> input.copyTo(out); session.fsync(out) } }
                val back = PendingIntent.getBroadcast(
                    context, id, Intent(context, UpdateResult::class.java).setPackage(context.packageName),
                    PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_MUTABLE,
                )
                session.commit(back.intentSender)
            }
        } catch (e: Exception) {
            // A session begun and never committed stays open in the system until it is abandoned.
            try { installer.abandonSession(id) } catch (_: Exception) { /* already gone */ }
            throw e
        }
    }

    /** What the system's installer answered, from [UpdateResult]. */
    fun answered(refusal: String?) { trouble = refusal?.let { Words.updateRefused(it) } }
}

/** The system's installer answers here: it asks the person once, or says why it did not install. */
class UpdateResult : android.content.BroadcastReceiver() {
    override fun onReceive(context: Context, intent: Intent) {
        when (intent.getIntExtra(PackageInstaller.EXTRA_STATUS, PackageInstaller.STATUS_FAILURE)) {
            PackageInstaller.STATUS_PENDING_USER_ACTION -> {
                @Suppress("DEPRECATION")
                val ask = intent.getParcelableExtra<Intent>(Intent.EXTRA_INTENT)
                ask?.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK)?.let { context.startActivity(it) }
            }
            // The application is replaced and restarted: there is nothing left to say.
            PackageInstaller.STATUS_SUCCESS -> { /* nothing to say */ }
            else -> Releases.answered(intent.getStringExtra(PackageInstaller.EXTRA_STATUS_MESSAGE) ?: "?")
        }
    }
}

/**
 * At most [limit] bytes of the stream. `readNBytes` is of API 33 and the application runs from 31: lint says it, and an
 * Android 12 phone would have answered `NoSuchMethodError` at the first update check that reached the sums.
 */
private fun java.io.InputStream.readUpTo(limit: Int): ByteArray {
    val out = java.io.ByteArrayOutputStream()
    val buffer = ByteArray(8192)
    var left = limit
    while (left > 0) {
        val n = read(buffer, 0, minOf(buffer.size, left))
        if (n < 0) break
        out.write(buffer, 0, n)
        left -= n
    }
    return out.toByteArray()
}
