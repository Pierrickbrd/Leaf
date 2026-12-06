package github.pierrickbrd.leaf

import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.setValue
import kotlinx.coroutines.flow.MutableSharedFlow
import kotlinx.coroutines.flow.SharedFlow

/**
 * What an action says it changed, so that only that is drawn again. A series named here is asked for
 * alone (`GET /series/{id}`…) and each place patches its own item in its own list, where it stands:
 * nothing is reloaded, nothing scrolls back. A place that is not on screen misses the event and asks
 * for itself when it comes back.
 *
 * [tick] is for what names nothing — a scan — and is the one case where a list asks again whole.
 */
object Changes {
    var tick by mutableIntStateOf(0)
        private set

    /** What a profile has read moved, here or on another device: what draws a reading state asks again. */
    var reading by mutableIntStateOf(0)
        private set

    /** The devices of the library moved: the list of them, where it is shown. */
    var devices by mutableIntStateOf(0)
        private set

    /** The profiles moved — who exists, what one keeps of its reading — as the server said, for what is drawn from them. */
    var profiles by mutableIntStateOf(0)
        private set

    /** A scan began, moved or ended, wherever it was started: what the settings say of the last one. */
    var scans by mutableIntStateOf(0)
        private set

    private val named = MutableSharedFlow<String>(extraBufferCapacity = 32)
    val series: SharedFlow<String> get() = named

    fun happened() { tick++ }

    /**
     * What the server said moved (`Live`), as far as what is drawn from it: the lists ask again whole for the
     * catalogue, for a reading state, for the devices, for a scan. The profiles and the libraries are not here:
     * they are the home's own, which holds who reads and which library is open.
     */
    fun said(domains: Set<Domain>) {
        // What a series is made of — a strip, volumes beside chapters — was asked once and kept.
        // A series seen before is drawn from memory while it is asked for again: what moved is not shown for a moment.
        if (Domain.Catalogue in domains || Domain.Progress in domains) SeriesCache.forget()
        if (Domain.Catalogue in domains) { HomeModel.forgetShapes(); tick++ }
        if (Domain.Progress in domains) reading++
        if (Domain.Devices in domains) devices++
        if (Domain.Scan in domains) scans++
    }

    /** A reading state moved while it could not be drawn (the book was open), and is drawn now. */
    fun profileMoved() { profiles++ }
    fun readingMoved() { SeriesCache.forget(); reading++ }
    fun touched(seriesId: String) { named.tryEmit(seriesId) }
}
