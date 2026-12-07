# The Ubuntu client. Qt 6 with QML, and the logic behind it in C++.
#
# Why the two rather than QML alone: everything that has to be right lives in C++ — talking
# to the server, holding the model, deciding what a screen means — and QML describes the
# screen. The boundary is a handful of QObject types exposed to the engine, so the parts
# that need testing can be tested without a window.
cmake_minimum_required(VERSION 3.21)

file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" LEAF_VERSION LIMIT_COUNT 1)
project(leaf-desktop VERSION ${LEAF_VERSION} LANGUAGES CXX)

# The icon is a resource of the executable on Windows, compiled by `windres`.
if(WIN32)
    enable_language(RC)
endif()

include(GNUInstallDirs)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Warnings are errors, as they are on the server. This block has one chance to establish
# that, and it is now — a codebase that has learnt to ignore its warnings never unlearns it.
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# The sources are UTF-8, and so is what they compile to — pinned rather than inherited, so a
# machine with an odd locale builds the same bytes as this one. Every literal in this client
# is UTF-16 (`u"…"_s`), so a title in any script survives from the source to the screen, and
# no literal has to be judged ASCII by whoever writes it.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

# DBus is asked for by name although qtkeychain already pulls it in for the keyring: a
# link that happens to work through somebody else's dependency breaks the day they drop it.
#
# Windows has no D-Bus: the desktop's notifications, text size and palette are asked of the
# session bus on Linux, and of the system's own services there (see `Boot.h`). What is
# Linux's alone is listed once here, so that every target takes the same answer.
if(WIN32)
    set(LEAF_DBUS_COMPONENT "")
    set(LEAF_DBUS_LIB "")
    set(LEAF_NOTIFIER_SOURCES src/WindowsNotifier.h src/WindowsNotifier.cpp)
    set(LEAF_DESKTOP_TEXT_SOURCES "")
    set(LEAF_WIDGETS_COMPONENT Widgets)
    set(LEAF_WIDGETS_LIB Qt6::Widgets)
else()
    set(LEAF_DBUS_COMPONENT DBus)
    set(LEAF_DBUS_LIB Qt6::DBus)
    set(LEAF_NOTIFIER_SOURCES src/Notifier.h src/Notifier.cpp)
    set(LEAF_DESKTOP_TEXT_SOURCES src/DesktopText.h src/DesktopText.cpp)
    set(LEAF_WIDGETS_COMPONENT "")
    set(LEAF_WIDGETS_LIB "")
endif()
find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Quick QuickControls2 Network Concurrent ${LEAF_DBUS_COMPONENT} ${LEAF_WIDGETS_COMPONENT} Test LinguistTools)
# The session keyring — GNOME's or KDE's, and the code never learns which.
find_package(Qt6Keychain REQUIRED)
# The archive reader unpacks one small member of a CBZ and never a page — see Cbz.h.
find_package(ZLIB REQUIRED)

qt_standard_project_setup(REQUIRES 6.4)

# The QR code « Relier un autre appareil » draws: Nayuki's QR Code generator, C++ edition,
# vendored as it was published and never edited — tag v1.8.0 of
# github.com/nayuki/QR-Code-generator (tag object 7ad95ce, commit 720f62b), MIT, licence
# beside the files. Vendored rather than found: no distribution packages the C++ edition,
# and two files of pure computation are cheaper to carry than a dependency to install.
#
# Its own library, built without `-Werror`: our warnings are our rules, and an upstream file
# kept byte for byte is not ours to make obey them. The headers are SYSTEM for the same
# reason, so that what they say is not counted against the file that includes them.
add_library(qrcodegen STATIC third_party/qrcodegen/qrcodegen.cpp)
target_compile_options(qrcodegen PRIVATE -Wno-error)
target_include_directories(qrcodegen SYSTEM INTERFACE third_party/qrcodegen)

# `WIN32` is the graphical subsystem on Windows — no console window behind the application —
# and is ignored everywhere else.
qt_add_executable(leaf-desktop WIN32
    src/main.cpp
    src/Boot.h
    src/Boot.cpp
    src/Settings.h
    src/Settings.cpp
    src/Server.h
    src/Server.cpp
    src/Pinning.h
    src/Pinning.cpp
    src/Link.h
    src/Link.cpp
    src/Linking.h
    src/Linking.cpp
    src/Bond.h
    src/Bond.cpp
    src/QrImage.h
    src/QrImage.cpp
    src/Doorbell.h
    src/Doorbell.cpp
    src/Api.h
    src/Api.cpp src/ApiImport.cpp
    src/Theme.h
    src/Theme.cpp
    src/Words.h
    src/Words.cpp
    src/Spreads.h
    src/Spreads.cpp
    src/Fonts.h
    src/Fonts.cpp
    src/Widths.h
    src/Widths.cpp
    ${LEAF_DESKTOP_TEXT_SOURCES}
    src/Isbn.h
    src/Isbn.cpp
    src/Navigation.h
    src/Navigation.cpp
    src/Settling.h
    src/Shelf.h
    src/Rearrange.cpp
    src/Preferences.h
    src/Preferences.cpp
    src/Health.h
    src/Health.cpp
    src/Updates.h
    src/Updates.cpp
    src/Profiles.h
    src/Profiles.cpp
    src/Libraries.h
    src/Libraries.cpp
    src/LibraryCaptions.h
    src/LibraryCaptions.cpp
    src/Scan.h
    src/Scan.cpp
    src/CachePurge.h
    src/CachePurge.cpp
    src/ReadingExport.h
    src/ReadingExport.cpp
    src/Shelf.cpp
    src/Cbz.h
    src/Cbz.cpp
    src/Manifest.h
    src/Manifest.cpp
    src/ComicInfo.h
    src/ComicInfo.cpp
    src/Facts.h
    src/Facts.cpp
    src/Orders.h
    src/Orders.cpp
    src/Fold.h
    src/Fold.cpp
    src/Shape.h
    src/Shape.cpp
    src/Card.h
    src/Card.cpp
    src/Carrier.h
    src/Carrier.cpp
    src/ImportRows.h
    src/ImportRows.cpp
    src/Imports.h
    src/Imports.cpp
    src/ImportTally.h
    src/ImportTally.cpp
    src/ImportQueue.h
    src/ImportQueue.cpp
    src/ImportOffers.h
    src/ImportOffers.cpp
    src/ImportCaptions.h
    src/ImportCaptions.cpp
    src/DropCaptions.h
    src/DropCaptions.cpp
    src/RecapCaptions.h
    src/RecapCaptions.cpp
    src/ReviewCaptions.h
    src/ReviewCaptions.cpp
    src/SheetCaptions.h
    src/SheetCaptions.cpp
    src/Review.h
    src/Review.cpp src/ReviewView.cpp src/ReviewTicks.cpp src/ReviewEdits.cpp src/ReviewInternals.h
    src/Sagas.h
    src/Sagas.cpp
    src/Aimed.h
    src/Aimed.cpp
    src/OrderEditor.h
    src/OrderEditor.cpp
    src/OrderDraft.h
    src/OrderDraft.cpp
    src/CardCaptions.h
    src/CardCaptions.cpp
    src/KeyShapes.h
    src/ReaderCaptions.h
    src/ReaderCaptions.cpp
    src/Search.h
    src/Search.cpp
    src/Captions.h
    src/Captions.cpp
    src/BarCaptions.h
    src/BarCaptions.cpp
    src/Filters.h
    src/Filters.cpp
    src/Resume.h
    src/Resume.cpp
    src/Changes.h
    src/Changes.cpp
    src/Reader.h
    src/Reader.cpp
    src/Series.h
    src/Series.cpp
    src/Description.h
    src/Description.cpp
    src/Entries.h
    src/Entries.cpp
    src/SeriesCaptions.h
    src/SeriesCaptions.cpp
    src/Elsewhere.h
    src/Elsewhere.cpp
    src/Library.h
    src/Library.cpp
    src/Erasure.h
    src/Erasure.cpp
    src/Exports.h
    src/Exports.cpp
    src/ExportPlan.h
    src/ExportPlan.cpp
    src/Commands.h
    src/Commands.cpp
    src/Editing.h
    src/Editing.cpp
    src/Selection.h
    src/Selection.cpp
    src/Toasts.h
    src/Toasts.cpp
    src/Warnings.h
    src/Warnings.cpp
    ${LEAF_NOTIFIER_SOURCES}
    src/Covers.h
    src/Covers.cpp
    src/CoverTone.h
    src/CoverTone.cpp
)

# Every QML file is addressed under the module by its path below `qml/`, so the tree on disk
# and the tree the engine sees are the same tree. Without the alias each file would answer at
# `qrc:/qt/qml/Leaf/qml/…`, carrying the folder it happens to live in — a detail of the
# repository leaking into every import.
set(LEAF_QML
    qml/Main.qml
    qml/NavigationCursor.qml
    qml/KeyWalk.qml
    qml/CardAction.qml
    qml/FocusRing.qml
    qml/Pill.qml
    qml/ReadBar.qml
    qml/ReadCheck.qml
    qml/CoverVeil.qml
    qml/CoverNumber.qml
    qml/FollowsFocus.qml
    qml/ScrollVeil.qml
    qml/ActionButton.qml
    qml/BackButton.qml
    qml/BarButton.qml
    qml/BarBrand.qml
    qml/LeafToolTip.qml
    qml/LeafMenu.qml
    qml/LeafDialog.qml
    qml/LeafMenuItem.qml
    qml/AppBar.qml
    qml/ProfileSquare.qml
    qml/ReaderRing.qml
    qml/WhoReads.qml
    qml/CodeDialog.qml
    qml/ProfileDialog.qml
    qml/CodeBox.qml
    qml/ProfileRemoval.qml
    qml/DialogBody.qml
    qml/FilterChip.qml
    qml/GenrePill.qml
    qml/FilterPills.qml
    qml/LeafCheck.qml
    qml/LevelMark.qml
    qml/ImportDialog.qml
    qml/ImportRecap.qml
    qml/SendMark.qml
    qml/ImportSteps.qml
    qml/ImportReview.qml
    qml/ReviewRail.qml
    qml/ReviewList.qml
    qml/ReviewSheet.qml
    qml/ReviewGrouped.qml
    qml/ReviewField.qml
    qml/ReviewChoice.qml
    qml/ReviewChoices.qml
    qml/ReviewCompare.qml
    qml/ReviewSplice.qml
    qml/ReviewKeep.qml
    qml/ReviewReadings.qml
    qml/ReviewCredits.qml
    qml/ImportLine.qml
    qml/ImportStatus.qml
    qml/QuietButton.qml
    qml/ReviewArcs.qml
    qml/ReviewChapters.qml
    qml/ReviewChaptersWindow.qml
    qml/ReviewArcsWindow.qml
    qml/ReviewOrders.qml
    qml/OrderSteps.qml
    qml/OrderStepRow.qml
    qml/OrderStepSheet.qml
    qml/DashedChip.qml
    qml/DashedEdge.qml
    qml/ReviewPlace.qml
    qml/RoleChip.qml
    qml/RoleMenu.qml
    qml/OriginChip.qml
    qml/FoldChevron.qml
    qml/SeriesTile.qml
    qml/ShelfSkeleton.qml
    qml/SearchSkeleton.qml
    qml/SkeletonBlock.qml
    qml/SkeletonField.qml
    qml/SettingsView.qml
    qml/ProfilesSection.qml
    qml/DevicesSection.qml
    qml/AboutSection.qml
    qml/SettingsTabs.qml
    qml/PageTab.qml
    qml/PopupPress.qml
    qml/RowWalk.qml
    qml/FadeIn.qml
    qml/FadeOut.qml
    qml/DarkVeil.qml
    qml/ReaderVeil.qml
    qml/Legend.qml
    qml/SummaryField.qml
    qml/FieldFrame.qml
    qml/Focus.qml
    qml/QuietNote.qml
    qml/SheetHeading.qml
    qml/SheetTitle.qml
    qml/Press.qml
    qml/SettingsCard.qml
    qml/SettingsChoice.qml
    qml/StepSlider.qml
    qml/SettingsStatus.qml
    qml/SettingsLine.qml
    qml/SettingsNote.qml
    qml/FilterPanel.qml
    qml/FilterAxis.qml
    qml/FilterValueRow.qml
    qml/LeafTextAction.qml
    qml/LeafField.qml
    qml/LeafSearchLine.qml
    qml/SearchSeriesGrid.qml
    qml/FileResultRow.qml
    qml/FileResultsView.qml
    qml/SearchLink.qml
    qml/SearchScopeTabs.qml
    qml/SearchWorkspace.qml
    qml/CoverShadow.qml
    qml/ResumeBand.qml
    qml/ShelfView.qml
    qml/WheelBoost.qml
    qml/ClosesTheGap.qml
    qml/ShelfNotice.qml
    qml/PageColumn.qml
    qml/PageStrip.qml
    qml/SectionHeading.qml
    qml/Card.qml
    qml/TileLines.qml
    qml/SeriesView.qml
    qml/SeriesHeader.qml
    qml/SeriesTabs.qml
    qml/SeriesDescription.qml
    qml/SeriesSkeleton.qml
    qml/FactColumn.qml
    qml/FactGrid.qml
    qml/VolumeRow.qml
    qml/ArcRow.qml
    qml/ChapterRange.qml
    qml/VolumeState.qml
    qml/ElsewhereTab.qml
    qml/ElsewhereBlock.qml
    qml/TileShelf.qml
    qml/MenuAction.qml
    qml/CommandMenu.qml
    qml/SelectionBar.qml
    qml/ExportBar.qml
    qml/ExportDialog.qml
    qml/PickMark.qml
    qml/PickHandler.qml
    qml/EraseDialog.qml
    qml/FileInfoDialog.qml
    qml/PeopleDialog.qml
    qml/VolumeFact.qml
    qml/DateField.qml
    qml/DateCalendar.qml
    qml/EditField.qml
    qml/LeafSelect.qml
    qml/TokenField.qml
    qml/SeriesEditDialog.qml
    qml/CoverChoice.qml
    qml/EntryEditDialog.qml
    qml/PagePicker.qml
    qml/VolumeTile.qml
    qml/LeafSwitch.qml
    qml/WarningLine.qml
    qml/BubbleCorner.qml
    qml/Toast.qml
    qml/ToastStack.qml
    qml/EditionSwitch.qml
    qml/IconButton.qml
    qml/IconStop.qml
    qml/CardLift.qml
    qml/CoverSkin.qml
    qml/Glyph.qml
    qml/RoundedCover.qml
    qml/MiniTile.qml
    qml/LinkView.qml
    qml/RelayDialog.qml
    qml/ReaderView.qml
    qml/ReaderBar.qml
    qml/ReaderDock.qml
    qml/ReaderScrub.qml
    qml/ReaderEndFace.qml
    qml/ReaderNextCard.qml
    qml/ReaderNextPopup.qml
    qml/ReaderPage.qml
    qml/ReaderSettings.qml
    qml/ReaderShortcuts.qml
    qml/ReaderSkeleton.qml
    qml/Keycap.qml
    qml/KeyRow.qml
    qml/RecoveryDialog.qml
    qml/IsbnKey.qml
    qml/ReaderVolumePanel.qml
    qml/ReaderStrip.qml
    qml/ReaderStripMark.qml
    qml/SealedPage.qml
    qml/PersonalDialog.qml
    qml/PaletteChoice.qml
    qml/LeaveDialog.qml
    qml/PersonalCard.qml
)
foreach(qml_file IN LISTS LEAF_QML)
    string(REGEX REPLACE "^qml/" "" alias "${qml_file}")
    set_source_files_properties(${qml_file} PROPERTIES QT_RESOURCE_ALIAS "${alias}")
endforeach()
set_source_files_properties(qml/ClosesTheGap.qml PROPERTIES QT_QML_SKIP_CACHEGEN TRUE)

set(LEAF_IMAGES
    qml/assets/cover-shadow-light.png
    qml/assets/cover-shadow-dark.png
    qml/assets/icons/add.svg
    qml/assets/icons/add_link.svg
    qml/assets/icons/arrow_back.svg
    qml/assets/icons/book.svg
    qml/assets/icons/book_2.svg
    qml/assets/icons/calendar_month.svg
    qml/assets/icons/drag_indicator.svg
    qml/assets/icons/expand_less.svg
    qml/assets/icons/bookmark.svg
    qml/assets/icons/check.svg
    qml/assets/icons/check_circle.svg
    qml/assets/icons/close.svg
    qml/assets/icons/cloud_done.svg
    qml/assets/icons/cloud_off.svg
    qml/assets/icons/collections_bookmark.svg
    qml/assets/icons/content_copy.svg
    qml/assets/icons/contrast.svg
    qml/assets/icons/crown.svg
    qml/assets/icons/dark_mode.svg
    qml/assets/icons/delete.svg
    qml/assets/icons/done_all.svg
    qml/assets/icons/download.svg
    qml/assets/icons/dns.svg
    qml/assets/icons/edit.svg
    qml/assets/icons/expand_more.svg
    qml/assets/icons/grid_view.svg
    qml/assets/icons/error.svg
    qml/assets/icons/info.svg
    qml/assets/icons/library_add.svg
    qml/assets/icons/light_mode.svg
    qml/assets/icons/lock.svg
    qml/assets/icons/lock_open.svg
    qml/assets/icons/more_vert.svg
    qml/assets/icons/public.svg
    qml/assets/icons/refresh.svg
    qml/assets/icons/remove.svg
    qml/assets/icons/remove_done.svg
    qml/assets/icons/search.svg
    qml/assets/icons/settings.svg
    qml/assets/icons/sort.svg
    qml/assets/icons/swap_horiz.svg
    qml/assets/icons/tune.svg
    qml/assets/icons/tabler-arrow-down.svg
    qml/assets/icons/tabler-arrow-left.svg
    qml/assets/icons/tabler-arrow-right.svg
    qml/assets/icons/tabler-arrow-up.svg
    qml/assets/icons/tabler-backspace.svg
    qml/assets/icons/tabler-hand-two-fingers.svg
    qml/assets/icons/tabler-keyboard.svg
    qml/assets/icons/tabler-minus.svg
    qml/assets/icons/tabler-mouse.svg
    qml/assets/icons/tabler-plus.svg
    qml/assets/icons/tabler-x.svg
    qml/assets/icons/upload.svg
    qml/assets/icons/view_list.svg
    qml/assets/icons/chevron_left.svg
    qml/assets/icons/chevron_right.svg
    qml/assets/icons/fullscreen.svg
    qml/assets/icons/fullscreen_exit.svg
    qml/assets/icons/keyboard_double_arrow_left.svg
    qml/assets/icons/keyboard_double_arrow_right.svg
    qml/assets/icons/menu_book.svg
    qml/assets/icons/play_arrow.svg
    qml/assets/icons/play_arrow_filled.svg
    qml/assets/icons/pause.svg
)
foreach(image_file IN LISTS LEAF_IMAGES)
    string(REGEX REPLACE "^qml/" "" alias "${image_file}")
    set_source_files_properties(${image_file} PROPERTIES QT_RESOURCE_ALIAS "${alias}")
endforeach()

set(LEAF_LOGOS
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-light.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-dark.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-mark-light.svg
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-mark-dark.svg
)
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-light.svg
    PROPERTIES QT_RESOURCE_ALIAS "assets/logos/leaf-light.svg")
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-dark.svg
    PROPERTIES QT_RESOURCE_ALIAS "assets/logos/leaf-dark.svg")
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-mark-light.svg
    PROPERTIES QT_RESOURCE_ALIAS "assets/logos/leaf-mark-light.svg")
set_source_files_properties(
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-mark-dark.svg
    PROPERTIES QT_RESOURCE_ALIAS "assets/logos/leaf-mark-dark.svg")

# A QML singleton must be declared before the module that lists it.
set_source_files_properties(qml/Press.qml qml/Focus.qml qml/TileLines.qml PROPERTIES QT_QML_SINGLETON_TYPE TRUE)

qt_add_qml_module(leaf-desktop
    URI Leaf
    VERSION 1.0
    DEPENDENCIES QtQuick
    # Spelled out, because the default moved: Qt 6.4 puts a module at `:/Leaf`, 6.5 and after
    # at `:/qt/qml/Leaf`. Fixing it here means the path in main.cpp is right on both, and is
    # the one `loadFromModule` resolves to on the versions that have it.
    RESOURCE_PREFIX "/qt/qml"
    QML_FILES ${LEAF_QML}
    RESOURCES ${LEAF_IMAGES} ${LEAF_LOGOS}
)

# The QML type registration Qt generates includes the headers by their bare name.
target_include_directories(leaf-desktop PRIVATE src)
target_compile_definitions(leaf-desktop PRIVATE LEAF_VERSION="${PROJECT_VERSION}")

# The fonts live at the root of the repository, shared, and are not copied here: duplicating
# font binaries to respect a build boundary would be paying dearly for a principle.
set(LEAF_FONTS
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/BarlowCondensed-SemiBold.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/BarlowCondensed-Bold.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/Inter_18pt-Regular.ttf
    ${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts/Inter_18pt-Medium.ttf
)
qt_add_resources(leaf-desktop "leaf-fonts"
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts"
    FILES ${LEAF_FONTS})
# The eight palettes of the personal libraries: the file `Theme` reads, and the one the guard
# `palettes_stay_distinct.py` checks, so there is one list and not a copy of it in C++.
qt_add_resources(leaf-desktop "leaf-palettes"
    PREFIX "/leaf"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/data"
    FILES data/palettes.json)

# The sentences are French in the source and said in other languages from a catalogue each
# (`translations/leaf_<code>.ts`, compiled to `:/i18n/leaf_<code>.qm` and chosen by
# `Words::chooseLanguage`). French has none: it is the source, and asking for it asks for
# nothing. `lupdate` reads `say("…")` as `tr("…")` — `say` is what `Words.cpp` calls, and the
# only way a sentence gets there — and is told the source is French so a new catalogue
# starts right. `cmake --build build --target update_translations` refreshes them.
qt_add_translations(leaf-desktop
    TS_FILES
        translations/leaf_de.ts
        translations/leaf_en.ts
        translations/leaf_es.ts
        translations/leaf_it.ts
        translations/leaf_ja.ts
        translations/leaf_nl.ts
        translations/leaf_pt_BR.ts
        translations/leaf_pt_PT.ts
    LUPDATE_OPTIONS -tr-function-alias tr+=say -source-language fr -locations none -no-obsolete
)

if(WIN32)
    target_sources(leaf-desktop PRIVATE windows/leaf.rc)
endif()

target_link_libraries(leaf-desktop PRIVATE
    Qt6::Core
    ${LEAF_DBUS_LIB}
    ${LEAF_WIDGETS_LIB}
    Qt6::Gui
    Qt6::Quick
    Qt6::QuickControls2
    Qt6::Network
    Qt6::Concurrent
    ZLIB::ZLIB
    qrcodegen
    ${QTKEYCHAIN_LIBRARIES}
)

enable_testing()

add_test(NAME reports-version COMMAND leaf-desktop --version)
add_test(NAME checks-startup COMMAND leaf-desktop --check-startup)
set_tests_properties(reports-version checks-startup
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

qt_add_executable(keeps-the-key tests/keeps_the_key.cpp src/Settings.h src/Settings.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp)
target_include_directories(keeps-the-key PRIVATE src)
target_link_libraries(keeps-the-key PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test ${QTKEYCHAIN_LIBRARIES})
# Offscreen, so it runs the same on a machine with no display and in a container.
add_test(NAME keeps-the-key COMMAND keeps-the-key)

qt_add_executable(talks-to-the-server
    tests/talks_to_the_server.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp)
target_include_directories(talks-to-the-server PRIVATE src)
target_link_libraries(talks-to-the-server PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME talks-to-the-server COMMAND talks-to-the-server)

qt_add_executable(hears-of-updates
    tests/hears_of_updates.cpp tests/Pretend.h
    src/Updates.h src/Updates.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Pinning.h src/Pinning.cpp)
target_include_directories(hears-of-updates PRIVATE src)
target_link_libraries(hears-of-updates PRIVATE Qt6::Core Qt6::Qml Qt6::Network Qt6::Test)
add_test(NAME hears-of-updates COMMAND hears-of-updates)

# Nothing here needs a window, an event loop or a keyring — it is a parser and a pile of
# JSON — so it runs applessly and stays the fastest test in the set.
qt_add_executable(reads-the-contract tests/reads_the_contract.cpp src/Api.h src/Api.cpp src/ApiImport.cpp)
target_include_directories(reads-the-contract PRIVATE src)
target_link_libraries(reads-the-contract PRIVATE Qt6::Core Qt6::Test)
add_test(NAME reads-the-contract COMMAND reads-the-contract)

# ComicInfo.xml read the way the server reads it: bytes in, fields out, no window.
qt_add_executable(reads-comicinfo tests/reads_comicinfo.cpp src/ComicInfo.h src/ComicInfo.cpp)
target_include_directories(reads-comicinfo PRIVATE src)
target_link_libraries(reads-comicinfo PRIVATE Qt6::Core Qt6::Test)
add_test(NAME reads-comicinfo COMMAND reads-comicinfo)

# The reading orders of a universe.json: inclusions, loops and ceilings as the server has them,
# and an order nobody edited written back as it came. No window.
qt_add_executable(reads-an-order tests/reads_an_order.cpp
    src/Orders.h src/Orders.cpp src/Fold.h src/Fold.cpp src/Shape.h src/Shape.cpp
    src/Manifest.h src/Manifest.cpp src/Cbz.h src/Cbz.cpp
    src/Api.h src/Words.h src/Words.cpp)
target_include_directories(reads-an-order PRIVATE src)
target_link_libraries(reads-an-order PRIVATE Qt6::Core Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_test(NAME reads-an-order COMMAND reads-an-order)

# Where every value of an import comes from: folders and archives written by the test, read
# through `Manifest` and `ComicInfo` into sheets. No window.
qt_add_executable(knows-each-field tests/knows_each_field.cpp
    src/Facts.h src/Facts.cpp src/Orders.h src/Orders.cpp src/ComicInfo.h src/ComicInfo.cpp src/Shape.h src/Shape.cpp
    src/Fold.h src/Fold.cpp
    src/Manifest.h src/Manifest.cpp src/Cbz.h src/Cbz.cpp
    src/Api.h src/Words.h src/Words.cpp)
target_include_directories(knows-each-field PRIVATE src)
target_link_libraries(knows-each-field PRIVATE Qt6::Core Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_test(NAME knows-each-field COMMAND knows-each-field)

# `Cbz` and zlib for a test that reads no archive: `Manifest`'s walk opens one per file to
# read the title it declares, which the tree shows beside the file name.
qt_add_executable(writes-french tests/writes_french.cpp
    src/Api.h src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Manifest.h src/Manifest.cpp
    src/Cbz.h src/Cbz.cpp)
target_include_directories(writes-french PRIVATE src)
target_link_libraries(writes-french PRIVATE Qt6::Core Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_test(NAME writes-french COMMAND writes-french)

# The catalogues are read where the build compiled them, not from the program's resources: a
# test that linked the program's would have to be the program.
qt_add_executable(speaks-other-languages tests/speaks_other_languages.cpp
    src/Api.h src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Manifest.h src/Manifest.cpp
    src/Cbz.h src/Cbz.cpp)
target_include_directories(speaks-other-languages PRIVATE src)
target_link_libraries(speaks-other-languages PRIVATE Qt6::Core Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_dependencies(speaks-other-languages release_translations)
target_compile_definitions(speaks-other-languages PRIVATE LEAF_QM_DIR="${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME speaks-other-languages COMMAND speaks-other-languages)

qt_add_executable(keeps-its-contrast tests/keeps_its_contrast.cpp
    src/Theme.h src/Theme.cpp src/Fonts.h src/Fonts.cpp)
target_include_directories(keeps-its-contrast PRIVATE src)
target_link_libraries(keeps-its-contrast PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
add_test(NAME keeps-its-contrast COMMAND keeps-its-contrast)

qt_add_executable(embeds-its-fonts tests/embeds_its_fonts.cpp src/Fonts.h src/Fonts.cpp)
target_include_directories(embeds-its-fonts PRIVATE src)
target_link_libraries(embeds-its-fonts PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
qt_add_resources(embeds-its-fonts "test-fonts"
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts"
    FILES ${LEAF_FONTS})
add_test(NAME embeds-its-fonts COMMAND embeds-its-fonts)

qt_add_executable(knows-its-widths tests/knows_its_widths.cpp
    src/Widths.h src/Widths.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Api.h)
target_include_directories(knows-its-widths PRIVATE src)
target_link_libraries(knows-its-widths PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
add_test(NAME knows-its-widths COMMAND knows-its-widths)

qt_add_executable(draws-the-isbn tests/draws_the_isbn.cpp src/Isbn.h src/Isbn.cpp)
target_include_directories(draws-the-isbn PRIVATE src)
target_link_libraries(draws-the-isbn PRIVATE Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
add_test(NAME draws-the-isbn COMMAND draws-the-isbn)

# Every cover and every resized page arrives as WebP, which Qt reads only through a plugin
# packaged apart from it: a client built without it compiles, links, opens, and shows nothing.
qt_add_executable(reads-webp tests/reads_webp.cpp)
target_link_libraries(reads-webp PRIVATE Qt6::Core Qt6::Gui Qt6::Test)
qt_add_resources(reads-webp "webp-fixture"
    PREFIX "/fixtures"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/tests"
    FILES tests/page.webp)
add_test(NAME reads-webp COMMAND reads-webp)

qt_add_executable(finds-its-way-back tests/finds_its_way_back.cpp
    src/Navigation.h src/Navigation.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Api.h)
target_include_directories(finds-its-way-back PRIVATE src)
target_link_libraries(finds-its-way-back PRIVATE Qt6::Core Qt6::Qml Qt6::Test)
add_test(NAME finds-its-way-back COMMAND finds-its-way-back)

# What the two targets that boot the whole window are built from: `crosses-the-seam`, which
# drives screens, and `holds-the-qml`, which holds the components one by one. The list was
# written once, inside the first; a second target would have copied seventy lines that the
# next added source reaches only one of.
set(LEAF_SEAM_SOURCES
    src/Boot.h src/Boot.cpp
    src/Covers.h src/Covers.cpp src/CoverTone.h src/CoverTone.cpp
    src/Card.h src/Card.cpp src/Carrier.h src/Carrier.cpp
    src/Facts.h src/Facts.cpp src/Orders.h src/Orders.cpp src/ComicInfo.h src/ComicInfo.cpp src/Shape.h src/Shape.cpp
    src/Fold.h src/Fold.cpp
    src/Imports.h src/Imports.cpp src/ImportCaptions.h src/ImportCaptions.cpp
    src/ImportRows.h src/ImportRows.cpp src/ImportTally.h src/ImportTally.cpp
    src/ImportQueue.h src/ImportQueue.cpp src/ImportOffers.h src/ImportOffers.cpp
    src/DropCaptions.h src/DropCaptions.cpp src/RecapCaptions.h src/RecapCaptions.cpp
    src/ReviewCaptions.h src/ReviewCaptions.cpp src/SheetCaptions.h src/SheetCaptions.cpp
    src/Review.h src/Review.cpp src/ReviewView.cpp src/ReviewTicks.cpp src/ReviewEdits.cpp src/ReviewInternals.h src/Sagas.h src/Sagas.cpp src/Aimed.h src/Aimed.cpp src/OrderEditor.h src/OrderEditor.cpp src/OrderDraft.h src/OrderDraft.cpp
    src/CardCaptions.h src/CardCaptions.cpp
    src/ReaderCaptions.h src/ReaderCaptions.cpp
    src/Cbz.h src/Cbz.cpp src/Manifest.h src/Manifest.cpp
    src/Settings.h src/Settings.cpp
    src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Link.h src/Link.cpp src/Linking.h src/Linking.cpp src/Bond.h src/Bond.cpp
    src/QrImage.h src/QrImage.cpp
    src/Doorbell.h src/Doorbell.cpp
    src/Fonts.h src/Fonts.cpp
    src/Theme.h src/Theme.cpp
    src/Words.h src/Words.cpp
    src/Widths.h src/Widths.cpp ${LEAF_DESKTOP_TEXT_SOURCES}
    src/Isbn.h src/Isbn.cpp
    src/Navigation.h src/Navigation.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp
    src/Rearrange.h src/Rearrange.cpp
    src/Shelf.h src/Shelf.cpp
    src/Search.h src/Search.cpp
    src/Captions.h src/Captions.cpp src/BarCaptions.h src/BarCaptions.cpp
    src/Filters.h src/Filters.cpp
    src/Health.h src/Health.cpp src/Updates.h src/Updates.cpp
    src/Profiles.h src/Profiles.cpp src/Libraries.h src/Libraries.cpp
    src/LibraryCaptions.h src/LibraryCaptions.cpp
    src/Scan.h src/Scan.cpp src/CachePurge.h src/CachePurge.cpp
    src/ReadingExport.h src/ReadingExport.cpp
    src/Preferences.h src/Preferences.cpp
    src/Resume.h src/Resume.cpp src/Changes.h src/Changes.cpp
    src/Reader.h src/Reader.cpp src/Spreads.h src/Spreads.cpp
    src/Series.h src/Series.cpp src/Description.h src/Description.cpp
    src/Entries.h src/Entries.cpp src/Rearrange.h src/Rearrange.cpp
    src/SeriesCaptions.h src/SeriesCaptions.cpp
    src/Elsewhere.h src/Elsewhere.cpp
    src/Library.h src/Library.cpp
    src/Erasure.h src/Erasure.cpp src/Exports.h src/Exports.cpp src/ExportPlan.h src/ExportPlan.cpp
    src/Commands.h src/Commands.cpp src/Editing.h src/Editing.cpp src/Fold.h src/Fold.cpp
    src/Selection.h src/Selection.cpp
    src/Toasts.h src/Toasts.cpp src/Warnings.h src/Warnings.cpp
    ${LEAF_NOTIFIER_SOURCES}
)

# The only test that loads real QML through a real engine. The tests on Navigation and Widths
# all reach the C++ directly; `opens.sh` proves a window comes up at all —
# but nothing between them proved that `import Leaf` in a `.qml` file actually resolves to
# these same objects. This target runs `Boot::run` exactly as `main` does, headless, and reads
# the singletons back afterwards to prove the seam holds both ways: the window picked up
# `Widths.window` from its own width, and `Theme` and `Navigation` answer as the C++ says they
# should.
qt_add_executable(crosses-the-seam
    tests/crosses_the_seam.h tests/crosses_the_seam.cpp tests/crosses_the_seam_2.cpp tests/crosses_the_seam_3.cpp
    tests/crosses_the_seam_4.cpp tests/crosses_the_seam_5.cpp tests/crosses_the_seam_6.cpp tests/Pretend.h
    ${LEAF_SEAM_SOURCES}
)
target_include_directories(crosses-the-seam PRIVATE src)
qt_add_qml_module(crosses-the-seam
    URI Leaf
    VERSION 1.0
    DEPENDENCIES QtQuick
    RESOURCE_PREFIX "/qt/qml"
    # Its own directory: the default is named from the URI alone, and `leaf-desktop` already
    # claims "Leaf" there. Same URI, same QML — this is the second build of one module, not a
    # second module, so only the output path needs to differ.
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/crosses-the-seam-qml/Leaf"
    QML_FILES ${LEAF_QML}
    RESOURCES ${LEAF_IMAGES} ${LEAF_LOGOS}
)
qt_add_resources(crosses-the-seam "leaf-fonts-for-the-seam-test"
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts"
    FILES ${LEAF_FONTS})
qt_add_resources(crosses-the-seam "leaf-palettes-for-the-seam-test"
    PREFIX "/leaf"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/data"
    FILES data/palettes.json)
target_link_libraries(crosses-the-seam PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Qml Qt6::Concurrent
    ${LEAF_DBUS_LIB} ${LEAF_WIDGETS_LIB} Qt6::Test ZLIB::ZLIB qrcodegen ${QTKEYCHAIN_LIBRARIES})
# The components one at a time, each alone in the window `Boot::run` opens: what a key does
# to a pill, what a screen reader is told of a switch, what a select answers with nothing to
# choose. `crosses-the-seam` reaches a component through the screen that holds it, and every
# case of it pays for the whole screen; a defect of the component itself is held here, by
# the item and not by the page. Same sources and same QML as the seam, a second build of the
# one module.
qt_add_executable(holds-the-qml
    tests/holds_the_qml.cpp
    ${LEAF_SEAM_SOURCES}
)
target_include_directories(holds-the-qml PRIVATE src)
qt_add_qml_module(holds-the-qml
    URI Leaf
    VERSION 1.0
    DEPENDENCIES QtQuick
    RESOURCE_PREFIX "/qt/qml"
    OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/holds-the-qml-qml/Leaf"
    QML_FILES ${LEAF_QML}
    RESOURCES ${LEAF_IMAGES} ${LEAF_LOGOS}
)
qt_add_resources(holds-the-qml "leaf-fonts-for-the-component-test"
    PREFIX "/fonts"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/../assets/fonts"
    FILES ${LEAF_FONTS})
qt_add_resources(holds-the-qml "leaf-palettes-for-the-component-test"
    PREFIX "/leaf"
    BASE "${CMAKE_CURRENT_SOURCE_DIR}/data"
    FILES data/palettes.json)
target_link_libraries(holds-the-qml PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::QuickControls2 Qt6::Network Qt6::Qml Qt6::Concurrent
    ${LEAF_DBUS_LIB} ${LEAF_WIDGETS_LIB} Qt6::Test ZLIB::ZLIB qrcodegen ${QTKEYCHAIN_LIBRARIES})
# Offscreen, and the test says so itself before the application exists: no window of it can
# reach the display of whoever runs `ctest`, and there is no pointer here to move.
add_test(NAME holds-the-qml COMMAND holds-the-qml)
set_tests_properties(holds-the-qml PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The test opens a real window, so it must never be registered bare: see the comment at the
# bottom of this file, where its display is settled.

# The shelf's model, against the same forty-line server. It holds rows, pages and says why it
# is empty — none of which needs a window, so none of it waits on the grid being written.
qt_add_executable(holds-a-shelf
    tests/holds_a_shelf.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Rearrange.h src/Rearrange.cpp src/Shelf.h src/Shelf.cpp)
target_include_directories(holds-a-shelf PRIVATE src)
target_link_libraries(holds-a-shelf PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-a-shelf COMMAND holds-a-shelf)

# The file rows returned beside the series grid. Like the shelf, this is HTTP state and words,
# not pixels, so every branch is exercised without constructing a window.
qt_add_executable(holds-the-imports
    tests/holds_the_imports.cpp tests/Pretend.h
    src/Card.h src/Card.cpp src/Carrier.h src/Carrier.cpp src/Aimed.h src/Aimed.cpp
    src/Facts.h src/Facts.cpp src/Orders.h src/Orders.cpp src/ComicInfo.h src/ComicInfo.cpp src/Shape.h src/Shape.cpp
    src/Fold.h src/Fold.cpp
    src/Imports.h src/Imports.cpp src/Cbz.h src/Cbz.cpp src/Manifest.h src/Manifest.cpp
    src/ImportRows.h src/ImportRows.cpp src/ImportTally.h src/ImportTally.cpp
    src/ImportQueue.h src/ImportQueue.cpp src/ImportOffers.h src/ImportOffers.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Server.h src/Server.cpp src/Settings.h src/Settings.cpp
    src/Pinning.h src/Pinning.cpp)
target_include_directories(holds-the-imports PRIVATE src)
target_link_libraries(holds-the-imports PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Concurrent Qt6::Test ZLIB::ZLIB ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-imports COMMAND holds-the-imports)

# The checking frame's model, against the same forty-line server: a tree, a list, counters,
# a sheet and a footer are decisions, and a decision drawn is one nobody can assert on.
qt_add_executable(holds-the-review
    tests/holds_the_review.cpp tests/Pretend.h tests/Zip.h
    src/Review.h src/Review.cpp src/ReviewView.cpp src/ReviewTicks.cpp src/ReviewEdits.cpp src/ReviewInternals.h src/Sagas.h src/Sagas.cpp src/Aimed.h src/Aimed.cpp
    src/Card.h src/Card.cpp src/Carrier.h src/Carrier.cpp
    src/Facts.h src/Facts.cpp src/Orders.h src/Orders.cpp src/ComicInfo.h src/ComicInfo.cpp src/Shape.h src/Shape.cpp
    src/Fold.h src/Fold.cpp
    src/Imports.h src/Imports.cpp src/Cbz.h src/Cbz.cpp src/Manifest.h src/Manifest.cpp
    src/ImportRows.h src/ImportRows.cpp src/ImportTally.h src/ImportTally.cpp
    src/ImportQueue.h src/ImportQueue.cpp src/ImportOffers.h src/ImportOffers.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Server.h src/Server.cpp src/Settings.h src/Settings.cpp
    src/Pinning.h src/Pinning.cpp)
target_include_directories(holds-the-review PRIVATE src)
target_link_libraries(holds-the-review PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Concurrent Qt6::Test ZLIB::ZLIB ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-review COMMAND holds-the-review)

# The draft of a universe's orders, against the same server: an inclusion offered, a loop
# greyed and a range refused are decisions made before the announcement would make them.
qt_add_executable(edits-an-order
    tests/edits_an_order.cpp tests/Pretend.h tests/Zip.h
    src/OrderEditor.h src/OrderEditor.cpp src/OrderDraft.h src/OrderDraft.cpp
    src/Card.h src/Card.cpp src/Carrier.h src/Carrier.cpp
    src/Facts.h src/Facts.cpp src/Orders.h src/Orders.cpp src/ComicInfo.h src/ComicInfo.cpp src/Shape.h src/Shape.cpp
    src/Fold.h src/Fold.cpp
    src/Imports.h src/Imports.cpp src/Cbz.h src/Cbz.cpp src/Manifest.h src/Manifest.cpp
    src/ImportRows.h src/ImportRows.cpp src/ImportTally.h src/ImportTally.cpp
    src/ImportQueue.h src/ImportQueue.cpp src/ImportOffers.h src/ImportOffers.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Server.h src/Server.cpp src/Settings.h src/Settings.cpp
    src/Pinning.h src/Pinning.cpp)
target_include_directories(edits-an-order PRIVATE src)
target_link_libraries(edits-an-order PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Concurrent Qt6::Test ZLIB::ZLIB ${QTKEYCHAIN_LIBRARIES})
add_test(NAME edits-an-order COMMAND edits-an-order)

# `Words.cpp` and `Qt6::Qml` for a test that draws nothing: the sentences these two
# modules show a reader live in `Words` like every other, and `Words.h` reaches
# `Navigation.h`, which is a QML element. The alternative was leaving nine French sentences
# where `tools/words_stay_french.py` cannot see them — one of them had carried an ordinary
# space before its « ? » since it was written.
qt_add_executable(describes-a-folder
    tests/describes_a_folder.cpp
    src/Manifest.h src/Manifest.cpp
    src/Cbz.h src/Cbz.cpp
    src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp)
target_include_directories(describes-a-folder PRIVATE src)
target_link_libraries(describes-a-folder PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_test(NAME describes-a-folder COMMAND describes-a-folder)

# What a dropped folder's shape suggests, on folders the test writes. `Cbz` and zlib for a
# test that opens no archive: `Manifest` links them, and the test proves they are not used.
qt_add_executable(reads-the-shape
    tests/reads_the_shape.cpp
    src/Shape.h src/Shape.cpp
    src/Manifest.h src/Manifest.cpp
    src/Cbz.h src/Cbz.cpp
    src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp)
target_include_directories(reads-the-shape PRIVATE src)
target_link_libraries(reads-the-shape PRIVATE
    Qt6::Core Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_test(NAME reads-the-shape COMMAND reads-the-shape)

qt_add_executable(opens-an-archive
    tests/opens_an_archive.cpp
    src/Cbz.h src/Cbz.cpp
    src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp)
target_include_directories(opens-an-archive PRIVATE src)
target_link_libraries(opens-an-archive PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test ZLIB::ZLIB)
add_test(NAME opens-an-archive COMMAND opens-an-archive)

qt_add_executable(keeps-a-preference
    tests/keeps_a_preference.cpp
    src/Preferences.h src/Preferences.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Navigation.h src/Navigation.cpp
    src/Widths.h src/Widths.cpp)
target_include_directories(keeps-a-preference PRIVATE src)
target_link_libraries(keeps-a-preference PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Test)
add_test(NAME keeps-a-preference COMMAND keeps-a-preference)

# What warns, and the restraint that makes it worth reading: three at a time, a success that
# goes and a failure that waits, and the desktop only when the window is not there.
qt_add_executable(warns-once
    tests/warns_once.cpp
    src/Preferences.h src/Preferences.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Navigation.h src/Navigation.cpp
    src/Widths.h src/Widths.cpp src/Toasts.h src/Toasts.cpp src/Warnings.h src/Warnings.cpp
    ${LEAF_NOTIFIER_SOURCES})
target_include_directories(warns-once PRIVATE src)
target_link_libraries(warns-once PRIVATE
    Qt6::Core ${LEAF_DBUS_LIB} ${LEAF_WIDGETS_LIB} Qt6::Gui Qt6::Qml Qt6::Test)
add_test(NAME warns-once COMMAND warns-once)

qt_add_executable(holds-the-search
    tests/holds_the_search.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Rearrange.h src/Rearrange.cpp
    src/Shelf.h src/Shelf.cpp src/Search.h src/Search.cpp
    src/Captions.h src/Captions.cpp src/BarCaptions.h src/BarCaptions.cpp)
target_include_directories(holds-the-search PRIVATE src)
target_link_libraries(holds-the-search PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-search COMMAND holds-the-search)

# The first card from /next. It owns state and wording, so it stays headless like the shelf.
qt_add_executable(holds-the-resume
    tests/holds_the_resume.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Resume.h src/Resume.cpp)
target_include_directories(holds-the-resume PRIVATE src)
target_link_libraries(holds-the-resume PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-resume COMMAND holds-the-resume)

# What the server says has moved, and the loop that waits for it. Headless, for the reason the
# resume band's is: it owns a loop and a state, and no scene.
qt_add_executable(holds-the-changes
    tests/holds_the_changes.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Changes.h src/Changes.cpp)
target_include_directories(holds-the-changes PRIVATE src)
target_link_libraries(holds-the-changes PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-changes COMMAND holds-the-changes)

# One series, as its own page draws it. Apart from the shelf's test because it answers a
# different question: not « what does a grid of many look like » but « what does a page of
# one say », which is where every French string of that screen is settled.
qt_add_executable(holds-the-series
    tests/holds_the_series.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Series.h src/Series.cpp src/Description.h src/Description.cpp)
target_include_directories(holds-the-series PRIVATE src)
target_link_libraries(holds-the-series PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-series COMMAND holds-the-series)

# The volumes tab: two answers married into one list, and the gaps that belong to neither.
qt_add_executable(holds-the-volumes
    tests/holds_the_volumes.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Entries.h src/Entries.cpp src/Rearrange.h src/Rearrange.cpp
    # `SeriesCaptions` speaks for the universe block as well, so it carries that block with it
    # wherever it is built: a caption bound to two models links against both.
    src/SeriesCaptions.h src/SeriesCaptions.cpp
    # And it says what the page holds, which is what `Series` knows.
    src/Series.h src/Series.cpp src/Description.h src/Description.cpp
    src/Elsewhere.h src/Elsewhere.cpp)
target_include_directories(holds-the-volumes PRIVATE src)
target_link_libraries(holds-the-volumes PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-volumes COMMAND holds-the-volumes)

# Where to go from a series that is not this series — and the ways through a universe, which
# are steps of works and not a list of editions sorted differently.
qt_add_executable(holds-elsewhere
    tests/holds_elsewhere.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Entries.h src/Entries.cpp src/Rearrange.h src/Rearrange.cpp src/SeriesCaptions.h src/SeriesCaptions.cpp
    src/Series.h src/Series.cpp src/Description.h src/Description.cpp
    src/Elsewhere.h src/Elsewhere.cpp)
target_include_directories(holds-elsewhere PRIVATE src)
target_link_libraries(holds-elsewhere PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-elsewhere COMMAND holds-elsewhere)

# The open book. `Library` comes with it, and with `Library` everything it tells: a page read
# is a series changed, and the test counts the one question that change is allowed to cost.
qt_add_executable(holds-the-reader
    tests/holds_the_reader.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Spreads.h src/Spreads.cpp src/Preferences.h src/Preferences.cpp
    src/Reader.h src/Reader.cpp
    src/Library.h src/Library.cpp
    src/Rearrange.h src/Rearrange.cpp src/Shelf.h src/Shelf.cpp
    src/Search.h src/Search.cpp src/Captions.h src/Captions.cpp
    src/Series.h src/Series.cpp src/Description.h src/Description.cpp
    src/Entries.h src/Entries.cpp src/Rearrange.h src/Rearrange.cpp src/SeriesCaptions.h src/SeriesCaptions.cpp
    src/Elsewhere.h src/Elsewhere.cpp)
target_include_directories(holds-the-reader PRIVATE src)
target_link_libraries(holds-the-reader PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-reader COMMAND holds-the-reader)

# How a volume's pages are shared out between screens, alone or in pairs. A pure function:
# no Qt object, so nothing here but the page list it is handed.
qt_add_executable(lays-out-pages
    tests/lays_out_pages.cpp
    src/Spreads.h src/Spreads.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp)
target_include_directories(lays-out-pages PRIVATE src)
target_link_libraries(lays-out-pages PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME lays-out-pages COMMAND lays-out-pages)

# What a deletion would take, asked before it is done. The one path in this client that
# unmakes a file, so every branch of it is walked here rather than on a screen.
qt_add_executable(weighs-a-deletion
    tests/weighs_a_deletion.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Erasure.h src/Erasure.cpp)
target_include_directories(weighs-a-deletion PRIVATE src)
target_link_libraries(weighs-a-deletion PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME weighs-a-deletion COMMAND weighs-a-deletion)

# What the three dots do: the marks, and the copy of an archive written to disk.
qt_add_executable(commands-the-library
    tests/commands_the_library.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Commands.h src/Commands.cpp src/Editing.h src/Editing.cpp src/Fold.h src/Fold.cpp src/Selection.h src/Selection.cpp)
target_include_directories(commands-the-library PRIVATE src)
target_link_libraries(commands-the-library PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME commands-the-library COMMAND commands-the-library)

# What an export writes to a disk: the manifests merged, the files streamed, and nothing left
# half-written when it stops.
qt_add_executable(writes-an-export
    tests/writes_an_export.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Fold.h src/Fold.cpp src/Exports.h src/Exports.cpp src/ExportPlan.h src/ExportPlan.cpp)
target_include_directories(writes-an-export PRIVATE src)
target_link_libraries(writes-an-export PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME writes-an-export COMMAND writes-an-export)

# The two axes the bandeau offers, and the rule that decides whether an axis exists at all.
# Headless like the shelf: a filter that is not offered is a decision, not a drawing.
# The decision behind a page replacing another: two lists of names, no Qt models, no server.
qt_add_executable(holds-the-order
    tests/holds_the_order.cpp
    src/Rearrange.h src/Rearrange.cpp)
target_include_directories(holds-the-order PRIVATE src)
target_link_libraries(holds-the-order PRIVATE Qt6::Core Qt6::Test)
add_test(NAME holds-the-order COMMAND holds-the-order)

# What the settings screen knows. Both models outlive any screen, so both are headless.
qt_add_executable(holds-the-server-state
    tests/holds_the_server_state.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Health.h src/Health.cpp src/Updates.h src/Updates.cpp src/Scan.h src/Scan.cpp
    src/CachePurge.h src/CachePurge.cpp src/ReadingExport.h src/ReadingExport.cpp)
target_include_directories(holds-the-server-state PRIVATE src)
target_link_libraries(holds-the-server-state PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-server-state COMMAND holds-the-server-state)

# Who reads. A refusal can arrive while any screen is on show, so the model is headless.
qt_add_executable(holds-the-profiles
    tests/holds_the_profiles.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Profiles.h src/Profiles.cpp)
target_include_directories(holds-the-profiles PRIVATE src)
target_link_libraries(holds-the-profiles PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-profiles COMMAND holds-the-profiles)

qt_add_executable(holds-the-libraries
    tests/holds_the_libraries.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Libraries.h src/Libraries.cpp)
target_include_directories(holds-the-libraries PRIVATE src)
target_link_libraries(holds-the-libraries PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-libraries COMMAND holds-the-libraries)

qt_add_executable(holds-the-filters
    tests/holds_the_filters.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Navigation.h src/Navigation.cpp src/Widths.h src/Widths.cpp
    src/Rearrange.h src/Rearrange.cpp src/Shelf.h src/Shelf.cpp
    src/Filters.h src/Filters.cpp)
target_include_directories(holds-the-filters PRIVATE src)
target_link_libraries(holds-the-filters PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME holds-the-filters COMMAND holds-the-filters)

# The key on the covers QML fetches for itself. Its live half needs two servers at once — the
# one configured, and another that must never be told the key.
qt_add_executable(puts-the-key-where-it-belongs
    tests/puts_the_key_where_it_belongs.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp
    src/Covers.h src/Covers.cpp)
target_include_directories(puts-the-key-where-it-belongs PRIVATE src)
target_link_libraries(puts-the-key-where-it-belongs PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME puts-the-key-where-it-belongs COMMAND puts-the-key-where-it-belongs)

# Which certificate is accepted, against a real TLS socket: the refusal happens inside a
# handshake, and only a server that heard nothing proves the key never left.
qt_add_executable(pins-a-certificate
    tests/pins_a_certificate.cpp
    src/Settings.h src/Settings.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp src/Covers.h src/Covers.cpp)
target_include_directories(pins-a-certificate PRIVATE src)
target_compile_definitions(pins-a-certificate PRIVATE
    LEAF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
target_link_libraries(pins-a-certificate PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME pins-a-certificate COMMAND pins-a-certificate)

# A pasted or clicked link, read into an address, a code and a pin: pure parsing.
qt_add_executable(reads-a-link tests/reads_a_link.cpp src/Link.h src/Link.cpp)
target_include_directories(reads-a-link PRIVATE src)
target_link_libraries(reads-a-link PRIVATE Qt6::Core Qt6::Test)
add_test(NAME reads-a-link COMMAND reads-a-link)

# Linking from a `leaf://` link, against a real TLS socket on 127.0.0.2 — an address a link
# reads as another machine, so the check is held to the link's fingerprint as it would be on
# the network. What the server heard is the proof that nothing left before « Relier ».
qt_add_executable(links-a-device
    tests/links_a_device.cpp
    src/Settings.h src/Settings.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Api.h src/Api.cpp src/ApiImport.cpp
    src/Pinning.h src/Pinning.cpp src/Link.h src/Link.cpp src/Linking.h src/Linking.cpp)
target_include_directories(links-a-device PRIVATE src)
target_compile_definitions(links-a-device PRIVATE
    LEAF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
target_link_libraries(links-a-device PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})
add_test(NAME links-a-device COMMAND links-a-device)

# The tab « Bibliothèque »: renamed, moved, unlinked — and revoked by the server — against
# real sockets, so that what a server heard is the proof the key went nowhere it should not.
# And another device relayed in: the link, its code withdrawn, the QR code drawn from it.
qt_add_executable(keeps-the-bond
    tests/keeps_the_bond.cpp tests/Pretend.h
    src/Settings.h src/Settings.cpp src/Server.h src/Server.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp
    src/Api.h src/Api.cpp src/ApiImport.cpp src/Pinning.h src/Pinning.cpp src/Link.h src/Link.cpp
    src/Linking.h src/Linking.cpp src/Bond.h src/Bond.cpp src/QrImage.h src/QrImage.cpp)
target_include_directories(keeps-the-bond PRIVATE src)
target_compile_definitions(keeps-the-bond PRIVATE
    LEAF_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
target_link_libraries(keeps-the-bond PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Network Qt6::Test qrcodegen
    ${QTKEYCHAIN_LIBRARIES})
add_test(NAME keeps-the-bond COMMAND keeps-the-bond)

# The QR code at a scale of 1,3333, where counting a module in item pixels and in screen pixels
# are not the same number. A program of its own: the scale is read once, when the application
# is created, and every other test runs at one.
qt_add_executable(draws-a-code-at-a-fractional-scale
    tests/draws_a_code_at_a_fractional_scale.cpp src/QrImage.h src/QrImage.cpp)
target_include_directories(draws-a-code-at-a-fractional-scale PRIVATE src)
target_link_libraries(draws-a-code-at-a-fractional-scale PRIVATE
    Qt6::Core Qt6::Gui Qt6::Quick Qt6::Test qrcodegen)
add_test(NAME draws-a-code-at-a-fractional-scale COMMAND draws-a-code-at-a-fractional-scale)

# The second launch handing its link to the first, over a real local socket. Each case names
# its own socket, so that a Leaf open on the machine running the test is never rung.
qt_add_executable(answers-the-doorbell
    tests/answers_the_doorbell.cpp src/Doorbell.h src/Doorbell.cpp)
target_include_directories(answers-the-doorbell PRIVATE src)
target_link_libraries(answers-the-doorbell PRIVATE Qt6::Core Qt6::Network Qt6::Test)
add_test(NAME answers-the-doorbell COMMAND answers-the-doorbell)

qt_add_executable(against-the-real-server EXCLUDE_FROM_ALL
    tests/against_real.cpp
    src/Settings.h src/Settings.cpp src/Words.h src/Words.cpp src/Fold.h src/Fold.cpp src/Server.h src/Server.cpp
    src/Pinning.h src/Pinning.cpp)
target_include_directories(against-the-real-server PRIVATE src)
target_link_libraries(against-the-real-server PRIVATE
    Qt6::Core Qt6::Gui Qt6::Qml Qt6::Network Qt6::Test ${QTKEYCHAIN_LIBRARIES})

# The Python guards (twelve). They run here as well as in continuous integration, because a check
# that only ever runs on a server is a check nobody notices going quiet.
add_test(NAME knows-the-contract
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/client_knows_the_contract.py)

add_test(NAME bytes-stay-utf8
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/bytes_stay_utf8.py)

add_test(NAME palettes-stay-distinct
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/palettes_stay_distinct.py)

add_test(NAME nothing-talks-to-the-console
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/nothing_talks_to_the_console.py)

add_test(NAME text-stays-plain
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/text_stays_plain.py)

add_test(NAME words-stay-french
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/words_stay_french.py)

add_test(NAME covers-stay-round
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/covers_stay_round.py)

add_test(NAME tests-stay-off-the-bus
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/tests_stay_off_the_bus.py)

add_test(NAME one-file-owns-it
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/one_file_owns_it.py)

add_test(NAME requests-stay-on-http1
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/requests_stay_on_http1.py)

add_test(NAME taps-stay-where-they-land
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/taps_stay_where_they_land.py)

# The phone's strings are the client's too, as far as a missing translation goes: one that
# reaches a release untranslated is read in French by someone who chose another language.
add_test(NAME android-speaks-every-language
    COMMAND python3 ${CMAKE_CURRENT_SOURCE_DIR}/../tools/android_speaks_every_language.py)

# These tests never need a scene graph, so the software-only offscreen platform keeps them
# independent of a desktop session.
set_tests_properties(keeps-the-key talks-to-the-server keeps-its-contrast embeds-its-fonts
    holds-a-shelf holds-the-search holds-the-resume holds-the-changes holds-the-filters holds-the-reader
    puts-the-key-where-it-belongs pins-a-certificate links-a-device answers-the-doorbell
    keeps-the-bond draws-a-code-at-a-fractional-scale
    PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

# The seam test verifies the rounded shader one pixel at a time. It therefore needs the real
# X11 scene graph, and it moves the cursor and takes window activation.
#
# It is registered plainly because the binary protects itself: its `main` re-executes it under
# `xvfb-run -a` with QT_QPA_PLATFORM=xcb and WAYLAND_DISPLAY removed, and fails naming xvfb-run
# when that is missing (see crosses_the_seam.cpp). On 22/10/2026 a registration through
# `xvfb-run` fixed `ctest` only, and a window still reached the desktop twice: a direct run of
# the binary, and `xvfb-run -a` on it without QT_QPA_PLATFORM=xcb, so Qt took the Wayland
# platform that a GNOME session advertises and ignored Xvfb. Nested under
# CI's own `xvfb-run -a ctest`, the inner one starts a second server and points DISPLAY at it.
#
# Cut in shares that run side by side. It took 390 s of the 450 the client's tests take, on a
# runner with four cores whose time it spent waiting for animations to end, not computing:
# 364 independent cases, the slowest 17 s. Each share starts on a display of its own, as the
# whole did, so none can move another's pointer. `LEAF_SHARD` hands each its cases, dealt out
# in turn, and a test beside them refuses a cut that loses or doubles one. CI runs
# the shares with `ctest -j`; a plain `ctest` runs them one after the other, which is the old
# time and the same coverage.
set(leaf_seam_shards 3)
math(EXPR leaf_seam_last "${leaf_seam_shards} - 1")
foreach(leaf_share RANGE 0 ${leaf_seam_last})
    add_test(NAME crosses-the-seam-${leaf_share} COMMAND crosses-the-seam)
    set_tests_properties(crosses-the-seam-${leaf_share} PROPERTIES
        ENVIRONMENT "LEAF_SHARD=${leaf_share}/${leaf_seam_shards}")
endforeach()
add_test(NAME crosses-the-seam-shares-hold-every-case
    COMMAND crosses-the-seam --shard-plan ${leaf_seam_shards})

# Every test its own home, emptied before each run. `QStandardPaths` test mode puts the
# preferences under `$HOME/.qttest`, one file for every executable: holds-the-reader left
# « Simple » there, six seam tests passed only when it had run first, and failed whenever
# ctest's ordering by cost put crosses-the-seam ahead of it — or after keeps-a-preference,
# which empties the file. Nothing a test target writes can now be read by another, nor by its
# own next run. Last in the file, so that it reaches every test above.
get_property(leaf_tests DIRECTORY PROPERTY TESTS)
set(leaf_test_homes ${CMAKE_CURRENT_BINARY_DIR}/test-homes)
add_test(NAME empties-the-test-homes COMMAND ${CMAKE_COMMAND} -E rm -rf ${leaf_test_homes})
set_tests_properties(empties-the-test-homes PROPERTIES FIXTURES_SETUP test-homes)
foreach(leaf_test IN LISTS leaf_tests)
    set_property(TEST ${leaf_test} APPEND PROPERTY ENVIRONMENT "HOME=${leaf_test_homes}/${leaf_test}")
    set_property(TEST ${leaf_test} APPEND PROPERTY FIXTURES_REQUIRED test-homes)
endforeach()

install(TARGETS leaf-desktop
    BUNDLE  DESTINATION .
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
)

if(NOT WIN32)
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/../assets/logos/leaf-dark.svg
        DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps
        RENAME leaf.svg
    )
    install(FILES ${CMAKE_CURRENT_SOURCE_DIR}/../packaging/leaf.desktop
        DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
endif()
