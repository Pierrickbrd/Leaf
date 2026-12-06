package github.pierrickbrd.leaf

import androidx.compose.ui.graphics.Color

/**
 * The colours a personal library wears, the desktop's own file (`desktop/data/palettes.json`) read
 * once and written here: the names are the ones the server keeps, and the values do not drift
 * from the other client's. In a personal library everything that is green takes the accent and
 * the page itself is tinted; the alert keeps its colour.
 */
class PaletteTokens(
    val paper: Color, val surface: Color, val onPaper: Color, val rule: Color, val ink: Color,
    val inkSoft: Color, val inkFaint: Color, val accent: Color, val wash: Color, val on: Color,
)

private fun Tokens(paper: Long, surface: Long, onPaper: Long, rule: Long, ink: Long, inkSoft: Long, inkFaint: Long, accent: Long, wash: Long, on: Long) =
    PaletteTokens(Color(paper), Color(surface), Color(onPaper), Color(rule), Color(ink), Color(inkSoft), Color(inkFaint), Color(accent), Color(wash), Color(on))

class Palette(val id: String, val name: String, val dark: PaletteTokens, val light: PaletteTokens)

object Palettes {
    val all: List<Palette> = listOf(
        Palette("terre-cuite", "Terre cuite",
            Tokens(0xFF110E0D, 0xFF1A1514, 0xFF221C1B, 0xFF352E2C, 0xFFEDE9E8, 0xFFA69996, 0xFF7C716E, 0xFFC9806F, 0xFF2F201D, 0xFF0C100E),
            Tokens(0xFFE1D6D3, 0xFFEDE6E4, 0xFFD5C9C5, 0xFFBAACA9, 0xFF1E1715, 0xFF5E5350, 0xFF726765, 0xFFB0644F, 0xFFD7BFB9, 0xFFFFFFFF)),
        Palette("ocre", "Ocre",
            Tokens(0xFF11100D, 0xFF1A1814, 0xFF221F1B, 0xFF35322C, 0xFFEDEBE8, 0xFFA6A096, 0xFF7C776E, 0xFFC79A58, 0xFF2E2619, 0xFF0C100E),
            Tokens(0xFFE1DCD3, 0xFFEDEAE4, 0xFFD5CFC5, 0xFFBAB3A9, 0xFF1E1A15, 0xFF5E5850, 0xFF726D65, 0xFFA97A35, 0xFFD6C8B4, 0xFFFFFFFF)),
        Palette("rose-poudre", "Rose poudré",
            Tokens(0xFF110D0E, 0xFF1A1416, 0xFF221B1D, 0xFF352C2F, 0xFFEDE8E9, 0xFFA6969B, 0xFF7C6E72, 0xFFC47F95, 0xFF2E1F24, 0xFF0C100E),
            Tokens(0xFFE1D3D7, 0xFFEDE4E7, 0xFFD5C5CA, 0xFFBAA9AE, 0xFF1E1518, 0xFF5E5054, 0xFF726569, 0xFFA8607A, 0xFFD5BCC5, 0xFFFFFFFF)),
        Palette("prune", "Prune",
            Tokens(0xFF110D11, 0xFF1A1419, 0xFF221B21, 0xFF352C34, 0xFFEDE8ED, 0xFFA696A4, 0xFF7C6E7A, 0xFF9A6B8F, 0xFF271C25, 0xFF0C100E),
            Tokens(0xFFE1D3DF, 0xFFEDE4EC, 0xFFD5C5D3, 0xFFBAA9B7, 0xFF1E151C, 0xFF5E505C, 0xFF726570, 0xFF80567A, 0xFFCDBACB, 0xFFFFFFFF)),
        Palette("lavande", "Lavande",
            Tokens(0xFF0E0D11, 0xFF15141A, 0xFF1C1B22, 0xFF2C2C35, 0xFFE8E8ED, 0xFF9896A6, 0xFF6F6E7C, 0xFF8B84C4, 0xFF22202E, 0xFF0C100E),
            Tokens(0xFFD3D1E3, 0xFFE4E3EF, 0xFFC5C3D7, 0xFFA9A7BB, 0xFF16151E, 0xFF51505E, 0xFF666572, 0xFF6F68AD, 0xFFBFBCD8, 0xFFFFFFFF)),
        Palette("ardoise", "Ardoise",
            Tokens(0xFF0D0F11, 0xFF14171A, 0xFF1B1E22, 0xFF2C3035, 0xFFE8EAED, 0xFF969DA6, 0xFF6E747C, 0xFF6F8FB8, 0xFF1D232C, 0xFF0C100E),
            Tokens(0xFFD1D9E3, 0xFFE3E8EF, 0xFFC3CCD7, 0xFFA7B0BB, 0xFF15191E, 0xFF50565E, 0xFF656A72, 0xFF506F9A, 0xFFB7C4D4, 0xFFFFFFFF)),
        Palette("brume", "Brume",
            Tokens(0xFF0D1111, 0xFF14191A, 0xFF1B2122, 0xFF2C3335, 0xFFE8ECED, 0xFF96A2A6, 0xFF6E797C, 0xFF6FA5B5, 0xFF1D282C, 0xFF0C100E),
            Tokens(0xFFD1DFE3, 0xFFE3ECEF, 0xFFC3D3D7, 0xFFA7B7BB, 0xFF151C1E, 0xFF505B5E, 0xFF656F72, 0xFF4F8798, 0xFFB7CDD4, 0xFFFFFFFF)),
        Palette("sable", "Sable",
            Tokens(0xFF11100D, 0xFF1A1814, 0xFF22201B, 0xFF35322C, 0xFFEDEBE8, 0xFFA6A096, 0xFF7C776E, 0xFFB3A07F, 0xFF2B271F, 0xFF0C100E),
            Tokens(0xFFE1DCD3, 0xFFEDEAE4, 0xFFD5D0C5, 0xFFBAB4A9, 0xFF1E1B15, 0xFF5E5950, 0xFF726D65, 0xFF968560, 0xFFD2CBBC, 0xFFFFFFFF)),
    )

    fun of(id: String?): Palette? = all.firstOrNull { it.id == id }
}
