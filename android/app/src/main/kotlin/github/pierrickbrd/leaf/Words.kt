package github.pierrickbrd.leaf

/**
 * Every French string of the client, in one place, with the wording of the desktop's
 * (`desktop/src/Words.cpp`, which is the authority). Typography is French: the typographic
 * apostrophe, and a no-break space inside « ».
 */
object Words {
    val LINK_INTRO: String get() = Strings.get(R.string.link_intro)
    val LINK_FIELD: String get() = Strings.get(R.string.link_field)
    const val LINK_PLACEHOLDER = "leaf://…"
    val DEVICE_NAME_FIELD: String get() = Strings.get(R.string.device_name_field)
    val DEVICE_NAME_HELP: String get() = Strings.get(R.string.device_name_help)
    val LINKING: String get() = Strings.get(R.string.linking)
    val NOT_A_LINK: String get() = Strings.get(R.string.not_a_link)
    val NO_LIBRARY_ANSWERS: String get() = Strings.get(R.string.no_library_answers)
    val LINK_NO_LONGER_VALID: String get() = Strings.get(R.string.link_no_longer_valid)
    val NAME_NOT_ACCEPTED: String get() = Strings.get(R.string.name_not_accepted)
    val CERTIFICATE_MISMATCH: String get() = Strings.get(R.string.certificate_mismatch)
    val SCAN_TITLE: String get() = Strings.get(R.string.scan_title)
    val SCAN_HINT: String get() = Strings.get(R.string.scan_hint)
    val SCAN_CARD_HELP: String get() = Strings.get(R.string.scan_card_help)
    val PASTE_INSTEAD: String get() = Strings.get(R.string.paste_instead)
    val NONE_LINKED: String get() = Strings.get(R.string.none_linked)
    val SCAN_CARD: String get() = Strings.get(R.string.scan_card)
    val PASTE_CARD: String get() = Strings.get(R.string.paste_card)
    val PASTE_CARD_HELP: String get() = Strings.get(R.string.paste_card_help)
    val LOOK: String get() = Strings.get(R.string.look)
    val LOOKING: String get() = Strings.get(R.string.looking)
    val LINK_TO_THIS: String get() = Strings.get(R.string.link_to_this)
    val CAMERA_REFUSED: String get() = Strings.get(R.string.camera_refused)
    val CANCEL: String get() = Strings.get(R.string.cancel)
    val WHO_READS: String get() = Strings.get(R.string.who_reads)
    val YOU_MARK: String get() = Strings.get(R.string.you_mark)
    val KEEP_ON_DEVICE: String get() = Strings.get(R.string.keep_on_device)
    val BACK_TO_SHELF: String get() = Strings.get(R.string.back_to_shelf)
    val SWITCH_NEEDS_CODE: String get() = Strings.get(R.string.switch_needs_code)
    val VALIDATE: String get() = Strings.get(R.string.validate)
    val WRONG_CODE: String get() = Strings.get(R.string.wrong_code)
    val DEVICE_UNLINKED: String get() = Strings.get(R.string.device_unlinked)
    fun otherApi(theirs: Int) = Strings.fmt(R.string.other_api, theirs)
    val SERVER_UNREACHABLE: String get() = Strings.get(R.string.server_unreachable)
    val RETRY: String get() = Strings.get(R.string.retry)
    val LINK_ANOTHER_LIBRARY: String get() = Strings.get(R.string.link_another_library)
    val NEW_PROFILE: String get() = Strings.get(R.string.new_profile)
    val ADD_PROFILE: String get() = Strings.get(R.string.add_profile)
    val FIELD_NAME: String get() = Strings.get(R.string.field_name)
    val FIELD_COLOR: String get() = Strings.get(R.string.field_color)
    val FIELD_ROLE: String get() = Strings.get(R.string.field_role)
    val ROLE_NOTE: String get() = Strings.get(R.string.role_note)
    val TAKEN_COLOR_NOTE: String get() = Strings.get(R.string.taken_color_note)
    val ROLE_READER: String get() = Strings.get(R.string.role_reader)
    val ROLE_RESTRICTED: String get() = Strings.get(R.string.role_restricted)
    val FIELD_MAX_AGE: String get() = Strings.get(R.string.field_max_age)
    val RIGHT_IMPORT: String get() = Strings.get(R.string.right_import)
    val RIGHT_EDIT: String get() = Strings.get(R.string.right_edit)
    val RIGHT_ERASE: String get() = Strings.get(R.string.right_erase)
    val RIGHTS_NOTE: String get() = Strings.get(R.string.rights_note)
    val FIELD_CODE: String get() = Strings.get(R.string.field_code)
    val FIELD_CODE_AGAIN: String get() = Strings.get(R.string.field_code_again)
    val MAKE_CODE: String get() = Strings.get(R.string.make_code)
    val MAKE_CODE_HELP: String get() = Strings.get(R.string.make_code_help)
    val CODE_ONCE: String get() = Strings.get(R.string.code_once)
    val CODE_TWICE: String get() = Strings.get(R.string.code_twice)
    val CREATE: String get() = Strings.get(R.string.create)
    val NAME_TAKEN_BY_PROFILE: String get() = Strings.get(R.string.name_taken_by_profile)
    val COLOR_TAKEN_BY_PROFILE: String get() = Strings.get(R.string.color_taken_by_profile)
    val NAME_EMPTY: String get() = Strings.get(R.string.name_empty)
    val CODES_DIFFER: String get() = Strings.get(R.string.codes_differ)
    val ADD_NEEDS_CODE: String get() = Strings.get(R.string.add_needs_code)
    val FIELD_BORN: String get() = Strings.get(R.string.field_born)
    val BORN_OUT_OF_RANGE: String get() = Strings.get(R.string.born_out_of_range)
    val AGE_LIMIT_NOTE: String get() = Strings.get(R.string.age_limit_note)
    val TAB_HOME: String get() = Strings.get(R.string.tab_home)
    val TAB_SHELF: String get() = Strings.get(R.string.tab_shelf)
    val TAB_SEARCH: String get() = Strings.get(R.string.tab_search)
    val TAB_SETTINGS: String get() = Strings.get(R.string.tab_settings)
    val SETTINGS_PROFILE: String get() = Strings.get(R.string.settings_profile)
    val SERIES_TAB_VOLUMES: String get() = Strings.get(R.string.series_tab_volumes)
    val SERIES_TAB_DESCRIPTION: String get() = Strings.get(R.string.series_tab_description)
    val SERIES_TAB_ALSO: String get() = Strings.get(R.string.series_tab_also)
    val VOLUME_READ: String get() = Strings.get(R.string.volume_read)
    val MENU_INFO: String get() = Strings.get(R.string.menu_info)
    val INFO_SERIES: String get() = Strings.get(R.string.info_series)
    val ISBN_TOUCH: String get() = Strings.get(R.string.isbn_touch)
    val ISBN_COPIED: String get() = Strings.get(R.string.isbn_copied)
    val INFO_CHAPTER_LIST: String get() = Strings.get(R.string.info_chapter_list)
    val INFO_TYPE: String get() = Strings.get(R.string.info_type)
    val INFO_STATUS: String get() = Strings.get(R.string.info_status)
    val INFO_UNIVERSE: String get() = Strings.get(R.string.info_universe)
    val INFO_CONTENT: String get() = Strings.get(R.string.info_content)
    val INFO_CHAPTERS: String get() = Strings.get(R.string.info_chapters)
    val VOLUME_STARTED: String get() = Strings.get(R.string.volume_started)
    val INFO_AUTHORS: String get() = Strings.get(R.string.info_authors)
    val INFO_ARTISTS: String get() = Strings.get(R.string.info_artists)
    val INFO_PAGES: String get() = Strings.get(R.string.info_pages)
    val INFO_PUBLISHED: String get() = Strings.get(R.string.info_published)
    val INFO_ISBN: String get() = Strings.get(R.string.info_isbn)
    val INFO_READ: String get() = Strings.get(R.string.info_read)
    val INFO_FILE: String get() = Strings.get(R.string.info_file)
    val INFO_SIZE: String get() = Strings.get(R.string.info_size)
    val INFO_ADDED: String get() = Strings.get(R.string.info_added)
    val CLOSE: String get() = Strings.get(R.string.close)
    val SERIES_MARK_READ: String get() = Strings.get(R.string.series_mark_read)
    val SERIES_MARK_UNREAD: String get() = Strings.get(R.string.series_mark_unread)
    val VOLUME_MARK_READ: String get() = Strings.get(R.string.volume_mark_read)
    val VOLUME_MARK_UNREAD: String get() = Strings.get(R.string.volume_mark_unread)
    val SERIES_UNREACHABLE: String get() = Strings.get(R.string.series_unreachable)
    val SERIES_UNREACHABLE_HELP: String get() = Strings.get(R.string.series_unreachable_help)
    val FACT_PUBLISHER: String get() = Strings.get(R.string.fact_publisher)
    val FACT_LANGUAGE: String get() = Strings.get(R.string.fact_language)
    val FACT_YEARS: String get() = Strings.get(R.string.fact_years)
    val FACT_DIRECTION: String get() = Strings.get(R.string.fact_direction)
    val ALSO_EDITIONS: String get() = Strings.get(R.string.also_editions)
    val ALSO_UNIVERSE: String get() = Strings.get(R.string.also_universe)
    fun updateAvailable(version: String) = Strings.fmt(R.string.update_available, version)
    val UPDATE_INSTALL: String get() = Strings.get(R.string.update_install)
    val UPDATE_DOWNLOADING: String get() = Strings.get(R.string.update_downloading)
    val UPDATE_ALLOW: String get() = Strings.get(R.string.update_allow)
    val UPDATE_UNVERIFIED: String get() = Strings.get(R.string.update_unverified)
    fun updateFailed(why: String) = Strings.fmt(R.string.update_failed, why)
    fun updateRefused(why: String) = Strings.fmt(R.string.update_refused, why)
    val CHECK_UPDATES: String get() = Strings.get(R.string.check_updates)
    val CHECK_UPDATES_DETAIL: String get() = Strings.get(R.string.check_updates_detail)
    val SERVER_BEHIND: String get() = Strings.get(R.string.server_behind)
    fun serverBehindDetail(server: String, application: String) = Strings.fmt(R.string.server_behind_detail, server, application)
    fun serverBehindLine(application: String) = Strings.fmt(R.string.server_behind_line, application)
    val SERVER_UPDATE_HOW: String get() = Strings.get(R.string.server_update_how)
    val WAY_OUTSIDE: String get() = Strings.get(R.string.way_outside)

    /** What a tile of a way says under its name, with the mark that it is the series being read: « 29 albums · ici ». */
    fun hereToo(detail: String) = if (detail.isEmpty()) Strings.get(R.string.way_here) else Strings.fmt(R.string.way_here_line, detail)

    /** « tome 7 » or « chapitre 98 »: what a step covers when it is one volume or one chapter. */
    fun stepOne(volumes: Boolean, n: Double) = Strings.fmt(if (volumes) R.string.step_volume else R.string.step_chapter, numberWord(n))

    /** « tomes 7 à 12 » or « chapitres 98 à 110 »: when it is a run. */
    fun stepRun(volumes: Boolean, from: Double, to: Double) =
        Strings.fmt(if (volumes) R.string.step_volumes else R.string.step_chapters, numberWord(from), numberWord(to))
    val ALSO_NOTHING: String get() = Strings.get(R.string.also_nothing)
    val KIND_EDITION: String get() = Strings.get(R.string.kind_edition)
    val KIND_SERIES: String get() = Strings.get(R.string.kind_series)
    val SERIES_NO_SUMMARY: String get() = Strings.get(R.string.series_no_summary)
    val PERSONAL_TITLE: String get() = Strings.get(R.string.personal_title)
    val RECOVERY_TITLE: String get() = Strings.get(R.string.recovery_title)
    val RECOVERY_EXPLAINED: String get() = Strings.get(R.string.recovery_explained)
    val RECOVERY_REDRAW: String get() = Strings.get(R.string.recovery_redraw)
    val RECOVERY_REDRAW_NOTE: String get() = Strings.get(R.string.recovery_redraw_note)
    val RECOVERY_SHOWN: String get() = Strings.get(R.string.recovery_shown)
    val RECOVERY_NOTED: String get() = Strings.get(R.string.recovery_noted)
    val RECOVERY_CURRENT_CODE: String get() = Strings.get(R.string.recovery_current_code)
    val RECOVERY_CURRENT_ASKED: String get() = Strings.get(R.string.recovery_current_asked)
    val RECOVERY_FORGOT: String get() = Strings.get(R.string.recovery_forgot)
    val RECOVERY_RECOVER_NOTE: String get() = Strings.get(R.string.recovery_recover_note)
    val RECOVERY_FIELD: String get() = Strings.get(R.string.recovery_field)
    val RECOVERY_NEW_CODE: String get() = Strings.get(R.string.recovery_new_code)
    val RECOVERY_NEW_CODE_AGAIN: String get() = Strings.get(R.string.recovery_new_code_again)
    val RECOVERY_REPLACE: String get() = Strings.get(R.string.recovery_replace)
    val RECOVERY_WRONG: String get() = Strings.get(R.string.recovery_wrong)
    val RECOVERY_WRONG_CURRENT: String get() = Strings.get(R.string.recovery_wrong_current)
    val RECOVERY_CODES_DIFFER: String get() = Strings.get(R.string.recovery_codes_differ)
    val RECOVERY_NO_CODE: String get() = Strings.get(R.string.recovery_no_code)
    val RECOVERY_NO_COMMAND: String get() = Strings.get(R.string.recovery_no_command)
    const val RECOVERY_COMMAND = "sudo leaf-server profile reset-code"
    val RECOVERY_COPY: String get() = Strings.get(R.string.recovery_copy)
    val SETTINGS_DEVICES: String get() = Strings.get(R.string.settings_devices)
    val DEVICES_THIS: String get() = Strings.get(R.string.devices_this)
    val DEVICES_NAME: String get() = Strings.get(R.string.devices_name)
    val DEVICES_RENAME: String get() = Strings.get(R.string.devices_rename)
    val DEVICES_RENAME_TITLE: String get() = Strings.get(R.string.devices_rename_title)
    val DEVICES_RENAME_HELP: String get() = Strings.get(R.string.devices_rename_help)
    val DEVICES_NAME_TAKEN: String get() = Strings.get(R.string.devices_name_taken)
    val DEVICES_NAME_INVALID: String get() = Strings.get(R.string.devices_name_invalid)
    val DEVICES_ONLY_THE_COMPUTER: String get() = Strings.get(R.string.devices_only_the_computer)
    val DEVICES_AT_OPENING: String get() = Strings.get(R.string.devices_at_opening)
    val DEVICES_ASK_WHO: String get() = Strings.get(R.string.devices_ask_who)
    val DEVICES_LINK_ANOTHER: String get() = Strings.get(R.string.devices_link_another)
    val DEVICES_LINK_INTRO: String get() = Strings.get(R.string.devices_link_intro)
    val DEVICES_LINK_COPY: String get() = Strings.get(R.string.devices_link_copy)
    val DEVICES_LINK_COPIED: String get() = Strings.get(R.string.devices_link_copied)
    val DEVICES_LINK_SAME_NETWORK: String get() = Strings.get(R.string.devices_link_same_network)
    val DEVICES_LINK_ONLY_HERE: String get() = Strings.get(R.string.devices_link_only_here)
    val DEVICES_LINK_REFUSED: String get() = Strings.get(R.string.devices_link_refused)
    val DEVICES_LINK_ANOTHER_ONE: String get() = Strings.get(R.string.devices_link_another_one)
    val DEVICES_LINK_PREPARING: String get() = Strings.get(R.string.devices_link_preparing)
    val DEVICES_LINK_EXPIRED: String get() = Strings.get(R.string.devices_link_expired)
    val DEVICES_OTHERS: String get() = Strings.get(R.string.devices_others)
    val DEVICES_NONE_OTHER: String get() = Strings.get(R.string.devices_none_other)
    val DEVICES_ONLY_ON_COMPUTER: String get() = Strings.get(R.string.devices_only_on_computer)
    val DEVICES_UNREADABLE: String get() = Strings.get(R.string.devices_unreadable)
    val PERSONAL_STATE: String get() = Strings.get(R.string.personal_state)
    val PERSONAL_STATE_OPEN: String get() = Strings.get(R.string.personal_state_open)
    val PERSONAL_STATE_LOCKED: String get() = Strings.get(R.string.personal_state_locked)
    val PERSONAL_STATE_ABSENT: String get() = Strings.get(R.string.personal_state_absent)
    val PERSONAL_STATE_SUSPENDED: String get() = Strings.get(R.string.personal_state_suspended)
    val PERSONAL_LOCK_AFTER_IDLE: String get() = Strings.get(R.string.personal_lock_after_idle)
    val PERSONAL_LOCK_NOW: String get() = Strings.get(R.string.personal_lock_now)
    val PERSONAL_CURRENT_PASSWORD: String get() = Strings.get(R.string.personal_current_password)
    val PERSONAL_CHANGE_TITLE: String get() = Strings.get(R.string.personal_change_title)
    val PERSONAL_CHANGE: String get() = Strings.get(R.string.personal_change)
    val PERSONAL_COLOUR: String get() = Strings.get(R.string.personal_colour)
    val PERSONAL_DELETE_LINE: String get() = Strings.get(R.string.personal_delete_line)
    val PERSONAL_DELETE_TITLE: String get() = Strings.get(R.string.personal_delete_title)
    val PERSONAL_DELETE_BODY: String get() = Strings.get(R.string.personal_delete_body)
    val PERSONAL_DELETE: String get() = Strings.get(R.string.personal_delete)
    val PERSONAL_CREATE_LINE: String get() = Strings.get(R.string.personal_create_line)
    val PERSONAL_SETTINGS: String get() = Strings.get(R.string.personal_settings)
    val PERSONAL_ASK_PASSWORD: String get() = Strings.get(R.string.personal_ask_password)
    val PERSONAL_PASSWORD: String get() = Strings.get(R.string.personal_password)
    val PERSONAL_PASSWORD_AGAIN: String get() = Strings.get(R.string.personal_password_again)
    val PERSONAL_NEW_PASSWORD: String get() = Strings.get(R.string.personal_new_password)
    val PERSONAL_PASSWORD_HELP: String get() = Strings.get(R.string.personal_password_help)
    val PERSONAL_PASSWORDS_DIFFER: String get() = Strings.get(R.string.personal_passwords_differ)
    val PERSONAL_PASSWORD_SHORT: String get() = Strings.get(R.string.personal_password_short)
    val PERSONAL_WRONG_PASSWORD: String get() = Strings.get(R.string.personal_wrong_password)
    val PERSONAL_WRONG_KEY: String get() = Strings.get(R.string.personal_wrong_key)
    val PERSONAL_OPEN: String get() = Strings.get(R.string.personal_open)
    val PERSONAL_OPENING: String get() = Strings.get(R.string.personal_opening)
    val PERSONAL_OPENING_NOTE: String get() = Strings.get(R.string.personal_opening_note)
    val FINGERPRINT_USE: String get() = Strings.get(R.string.fingerprint_use)
    val FINGERPRINT_NOTE: String get() = Strings.get(R.string.fingerprint_note)
    val FINGERPRINT_OPEN: String get() = Strings.get(R.string.fingerprint_open)
    val FINGERPRINT_TITLE: String get() = Strings.get(R.string.fingerprint_title)
    val FINGERPRINT_FAILED: String get() = Strings.get(R.string.fingerprint_failed)
    val FINGERPRINT_STOP: String get() = Strings.get(R.string.fingerprint_stop)
    val PERSONAL_FORGOTTEN: String get() = Strings.get(R.string.personal_forgotten)
    val PERSONAL_CREATE: String get() = Strings.get(R.string.personal_create)
    val PERSONAL_CREATE_NOTE: String get() = Strings.get(R.string.personal_create_note)
    val PERSONAL_LEAVE: String get() = Strings.get(R.string.personal_leave)
    val PERSONAL_OPEN_NOTE: String get() = Strings.get(R.string.personal_open_note)
    val PERSONAL_SUSPENDED: String get() = Strings.get(R.string.personal_suspended)
    val PERSONAL_KEY_NOTE: String get() = Strings.get(R.string.personal_key_note)
    val PERSONAL_COPY_KEY: String get() = Strings.get(R.string.personal_copy_key)
    val PERSONAL_KEY_WRITTEN: String get() = Strings.get(R.string.personal_key_written)
    val PERSONAL_RECOVER_NOTE: String get() = Strings.get(R.string.personal_recover_note)
    val PERSONAL_RECOVERY_KEY: String get() = Strings.get(R.string.personal_recovery_key)
    val PERSONAL_RECOVER: String get() = Strings.get(R.string.personal_recover)
    val EDIT_PROFILE: String get() = Strings.get(R.string.edit_profile)
    val SAVE: String get() = Strings.get(R.string.save)
    val SETTINGS_PROFILES: String get() = Strings.get(R.string.settings_profiles)
    val SETTINGS_CONNECTION: String get() = Strings.get(R.string.settings_connection)
    val SETTINGS_SERVER: String get() = Strings.get(R.string.settings_server)
    val SETTINGS_SERVER_STATE: String get() = Strings.get(R.string.settings_server_state)
    val SETTINGS_SERVER_VERSION: String get() = Strings.get(R.string.settings_server_version)
    val SETTINGS_CONNECTED: String get() = Strings.get(R.string.settings_connected)
    val SETTINGS_UNREACHABLE: String get() = Strings.get(R.string.settings_unreachable)
    val SETTINGS_CONTENT: String get() = Strings.get(R.string.settings_content)
    val SETTINGS_UNIVERSES: String get() = Strings.get(R.string.settings_universes)
    val SETTINGS_SERIES: String get() = Strings.get(R.string.settings_series)
    val SETTINGS_ELEMENTS: String get() = Strings.get(R.string.settings_elements)
    val SETTINGS_CHAPTERS: String get() = Strings.get(R.string.settings_chapters)
    val SETTINGS_PAGES: String get() = Strings.get(R.string.settings_pages)
    val SETTINGS_LAST_SCAN: String get() = Strings.get(R.string.settings_last_scan)
    val SETTINGS_SCAN: String get() = Strings.get(R.string.settings_scan)
    val SETTINGS_SCANNING: String get() = Strings.get(R.string.settings_scanning)
    val SETTINGS_NEVER_SCANNED: String get() = Strings.get(R.string.settings_never_scanned)
    val SETTINGS_PROGRESS_KEPT: String get() = Strings.get(R.string.settings_progress_kept)
    val SETTINGS_FINDINGS: String get() = Strings.get(R.string.settings_findings)
    val SETTINGS_LINK: String get() = Strings.get(R.string.settings_link)
    val SETTINGS_MANAGED: String get() = Strings.get(R.string.settings_managed)
    val SETTINGS_GENERAL: String get() = Strings.get(R.string.settings_general)
    val SETTINGS_ABOUT: String get() = Strings.get(R.string.settings_about)
    val SETTINGS_APPEARANCE: String get() = Strings.get(R.string.settings_appearance)
    val SETTINGS_BACKDROP: String get() = Strings.get(R.string.settings_backdrop)
    val SETTINGS_PAGE_CHANGE: String get() = Strings.get(R.string.settings_page_change)
    val SETTINGS_LIBRARY: String get() = Strings.get(R.string.settings_library)
    val SETTINGS_THIS_PHONE: String get() = Strings.get(R.string.settings_this_phone)
    val FIT_ORIGINAL: String get() = Strings.get(R.string.fit_original)
    val BACKDROP_BLACK: String get() = Strings.get(R.string.backdrop_black)
    val BACKDROP_GREY: String get() = Strings.get(R.string.backdrop_grey)
    val BACKDROP_WHITE: String get() = Strings.get(R.string.backdrop_white)
    val CHANGE_SLIDE: String get() = Strings.get(R.string.change_slide)
    val CHANGE_FADE: String get() = Strings.get(R.string.change_fade)
    val CHANGE_INSTANT: String get() = Strings.get(R.string.change_instant)
    val SETTINGS_READER: String get() = Strings.get(R.string.settings_reader)
    val SETTINGS_DEVICE: String get() = Strings.get(R.string.settings_device)
    val SETTINGS_THEME: String get() = Strings.get(R.string.settings_theme)
    val SETTINGS_DIRECTION: String get() = Strings.get(R.string.settings_direction)
    val SETTINGS_FIT: String get() = Strings.get(R.string.settings_fit)
    val SETTINGS_VERSION: String get() = Strings.get(R.string.settings_version)
    val SETTINGS_KEEP_AWAKE: String get() = Strings.get(R.string.settings_keep_awake)
    val SETTINGS_UNLINK: String get() = Strings.get(R.string.settings_unlink)
    val THEME_AUTO: String get() = Strings.get(R.string.theme_auto)
    val THEME_LIGHT: String get() = Strings.get(R.string.theme_light)
    val THEME_DARK: String get() = Strings.get(R.string.theme_dark)
    val DIRECTION_LTR: String get() = Strings.get(R.string.direction_ltr)
    val DIRECTION_RTL: String get() = Strings.get(R.string.direction_rtl)
    val DIRECTION_VERTICAL: String get() = Strings.get(R.string.direction_vertical)
    val FIT_HEIGHT: String get() = Strings.get(R.string.fit_height)
    val FIT_WIDTH: String get() = Strings.get(R.string.fit_width)
    val RESUME_READING: String get() = Strings.get(R.string.resume_reading)
    val RESUME: String get() = Strings.get(R.string.resume)
    val IN_PROGRESS: String get() = Strings.get(R.string.in_progress)
    val UP_NEXT: String get() = Strings.get(R.string.up_next)
    val NOTHING_STARTED: String get() = Strings.get(R.string.nothing_started)
    val NOTHING_STARTED_HELP: String get() = Strings.get(R.string.nothing_started_help)
    val BROWSE_SHELF: String get() = Strings.get(R.string.browse_shelf)
    val RECENTLY_ADDED: String get() = Strings.get(R.string.recently_added)
    val SHELF_EMPTY: String get() = Strings.get(R.string.shelf_empty)
    val SHELF_EMPTY_HELP: String get() = Strings.get(R.string.shelf_empty_help)
    val REFRESH: String get() = Strings.get(R.string.refresh)
    val LIBRARY_UNREACHABLE: String get() = Strings.get(R.string.library_unreachable)
    val LIBRARY_UNREACHABLE_HELP: String get() = Strings.get(R.string.library_unreachable_help)
    val READ_ALL: String get() = Strings.get(R.string.read_all)
    val READ_IN_PROGRESS: String get() = Strings.get(R.string.read_in_progress)
    val READ_UNREAD: String get() = Strings.get(R.string.read_unread)
    val READ_DONE: String get() = Strings.get(R.string.read_done)
    val SORT_NAME: String get() = Strings.get(R.string.sort_name)
    val SORT_ADDED: String get() = Strings.get(R.string.sort_added)
    val SORT_READ: String get() = Strings.get(R.string.sort_read)
    val SORT_VOLUMES: String get() = Strings.get(R.string.sort_volumes)
    val SORT_SHELF: String get() = Strings.get(R.string.sort_shelf)
    val AXIS_MEDIUM: String get() = Strings.get(R.string.axis_medium)
    val AXIS_STATUS: String get() = Strings.get(R.string.axis_status)
    val AXIS_GENRE: String get() = Strings.get(R.string.axis_genre)
    val AXIS_AUTHOR: String get() = Strings.get(R.string.axis_author)
    val AXIS_PUBLISHER: String get() = Strings.get(R.string.axis_publisher)
    val AXIS_LANGUAGE: String get() = Strings.get(R.string.axis_language)
    val FILTER: String get() = Strings.get(R.string.filter)
    val CLEAR: String get() = Strings.get(R.string.clear)
    val NOTHING_TO_FILTER: String get() = Strings.get(R.string.nothing_to_filter)
    val SHELF: String get() = Strings.get(R.string.shelf)
    val NO_SERIES_MATCHES: String get() = Strings.get(R.string.no_series_matches)
    val NO_SERIES_MATCHES_HELP: String get() = Strings.get(R.string.no_series_matches_help)
    val CLEAR_FILTERS: String get() = Strings.get(R.string.clear_filters)
    val SHELF_UNREACHABLE: String get() = Strings.get(R.string.shelf_unreachable)
    val SEARCH_PLACEHOLDER: String get() = Strings.get(R.string.search_placeholder)
    val SEARCH_ASK: String get() = Strings.get(R.string.search_ask)
    val SEARCH_ASK_HELP: String get() = Strings.get(R.string.search_ask_help)
    val SEARCH_PREVIEW: String get() = Strings.get(R.string.search_preview)
    val SEARCH_SERIES: String get() = Strings.get(R.string.search_series)
    val SEARCH_FILES: String get() = Strings.get(R.string.search_files)
    val SEARCH_FAILED: String get() = Strings.get(R.string.search_failed)
    val NOTHING_MATCHES: String get() = Strings.get(R.string.nothing_matches)
    val NO_EXACT_RESULT: String get() = Strings.get(R.string.no_exact_result)
    val KIND_VOLUME: String get() = Strings.get(R.string.kind_volume)
    val KIND_CHAPTER: String get() = Strings.get(R.string.kind_chapter)

    fun found(host: String) = Strings.fmt(R.string.found, host)

    fun foundDetail(pinned: Boolean, series: Int): String {
        val holds = if (series == 0) Strings.get(R.string.series_none) else Strings.plural(R.plurals.series_n, series)
        return if (pinned) Strings.fmt(R.string.found_verified, holds) else holds
    }

    fun enterCode(min: Int, max: Int) = Strings.fmt(R.string.enter_code, min, max)

    fun tooManyCodes(seconds: Int?) =
        if (seconds == null) Strings.get(R.string.too_many_codes_soon)
        else Strings.fmt(R.string.too_many_codes_in, secondsWord(seconds))

    private fun secondsWord(seconds: Int) = Strings.plural(R.plurals.seconds_n, seconds)

    /** The line under a profile's name: what it is, or how far it reads. */
    fun profileNote(profile: Profile, current: Boolean): String {
        val you = if (current) YOU_MARK else null
        val what = when (profile.kind) {
            Kind.Principal -> Strings.get(R.string.profile_principal)
            Kind.Reader -> null
            Kind.Restricted -> profile.maxAge?.let { Strings.fmt(R.string.profile_up_to, years(it)) } ?: ROLE_RESTRICTED
        }
        return listOfNotNull(what, you).joinToString(" · ")
    }

    fun badCode(min: Int, max: Int) = Strings.fmt(R.string.bad_code, min, max)

    fun years(age: Int) = Strings.plural(R.plurals.years_n, age)

    /** « 21 tomes · 3 lus »: what a series holds, and how much of it is read. */
    fun seriesCount(volumes: Int, read: Int, noun: Noun = Noun.Volume) =
        noun.counted(volumes) + if (read > 0) " · " + Strings.plural(R.plurals.read_n, read) else ""
    fun seriesSagas(volumes: Int, sagas: Int, noun: Noun = Noun.Volume) =
        noun.counted(volumes) + " · " + Strings.plural(R.plurals.sagas_n, sagas)
    fun seriesRead(read: Int, volumes: Int) =
        if (read == 0) Strings.get(R.string.series_not_started)
        else Strings.fmt(R.string.of_total, Strings.plural(R.plurals.read_volume, read), volumes)
    fun resumeAt(label: String, page: Int) = Strings.fmt(R.string.resume_at, label, page)
    fun startAt(label: String) = Strings.fmt(R.string.start_at, label)
    fun readAgain(label: String) = Strings.fmt(R.string.read_again, label)
    fun volumeLine(label: String, pages: Int) = "$label · " + pagesOnly(pages)
    fun pagesOnly(pages: Int) = Strings.plural(R.plurals.pages_n, pages)
    fun pagesShort(pages: Int) = Strings.fmt(R.string.pages_short, pages)
    fun volumeShort(label: String, pages: Int) = "$label · " + pagesShort(pages)
    fun chapterPage(page: Int) = Strings.fmt(R.string.chapter_page, page)

    /** « 12,4 Mio »: binary units, named as the desktop names them. */
    fun fileSize(bytes: Long): String {
        if (bytes < 1024) return Strings.fmt(R.string.unit_byte, bytes.toInt())
        val kio = Math.round(bytes / 1024.0)
        if (kio < 1024) return Strings.fmt(R.string.unit_kio, kio.toInt())
        val mio = bytes / 1048576.0
        if (Math.round(mio * 10) < 10240) return Strings.fmt(R.string.unit_mio, String.format(Strings.locale, "%.1f", mio))
        return Strings.fmt(R.string.unit_gio, String.format(Strings.locale, "%.1f", bytes / 1073741824.0))
    }

    /** « 4 mars 2015 », and « 1er mars 2015 » for the first in French. What is not a date is returned as it came. */
    fun publishedOn(iso: String): String = try {
        val d = java.time.LocalDate.parse(iso)
        if (Strings.locale.language == "fr") {
            (if (d.dayOfMonth == 1) "1er" else d.dayOfMonth.toString()) + " " +
                d.month.getDisplayName(java.time.format.TextStyle.FULL, Strings.locale) + " " + d.year
        } else {
            java.time.format.DateTimeFormatter.ofLocalizedDate(java.time.format.FormatStyle.LONG).withLocale(Strings.locale).format(d)
        }
    } catch (_: Exception) { iso }

    fun addedOn(millis: Long): String =
        java.time.format.DateTimeFormatter.ofLocalizedDateTime(java.time.format.FormatStyle.LONG, java.time.format.FormatStyle.SHORT)
            .withLocale(Strings.locale)
            .format(java.time.Instant.ofEpochMilli(millis).atZone(java.time.ZoneId.systemDefault()))

    /** The date and hour the scan last ran, as the person's language writes them. */
    fun scannedOn(millis: Long): String =
        java.time.format.DateTimeFormatter.ofLocalizedDateTime(java.time.format.FormatStyle.MEDIUM, java.time.format.FormatStyle.SHORT)
            .withLocale(Strings.locale)
            .format(java.time.Instant.ofEpochMilli(millis).atZone(java.time.ZoneId.systemDefault()))

    fun stretchRange(from: Double, to: Double) =
        if (from == to) Strings.fmt(R.string.volume_range_one, numberWord(from))
        else Strings.fmt(R.string.volume_range, numberWord(from), numberWord(to))

    fun seriesDirection(word: String) = Strings.fmt(R.string.series_direction, word)

    fun directionWord(value: String?) = Strings.get(
        when (value) {
            "LEFT_TO_RIGHT" -> R.string.direction_ltr
            "RIGHT_TO_LEFT" -> R.string.direction_rtl
            "VERTICAL" -> R.string.direction_vertical
            else -> R.string.direction_default
        },
    )

    fun devicesLinkLeft(seconds: Int) = Strings.fmt(R.string.devices_link_left, "${seconds / 60}:${"%02d".format(seconds % 60)}")
    fun devicesLinked(name: String?) =
        if (name.isNullOrBlank()) Strings.get(R.string.devices_linked_unnamed) else Strings.fmt(R.string.devices_linked_named, name)
    fun devicesSeen(moment: String) = Strings.fmt(R.string.devices_seen, moment)
    fun devicesNeverSeen() = Strings.get(R.string.devices_never_seen)
    fun devicesOpensOn(profile: String) = Strings.fmt(R.string.devices_opens_on, profile)

    /** What a request that got no answer ended on: the kind of failure and how long it took. */
    fun failureAfter(kind: String, seconds: Long) = Strings.fmt(R.string.failure_after, kind, seconds)

    fun fingerprintTaken(name: String) = Strings.fmt(R.string.fingerprint_taken, name)

    /** What the server said when it was not what was expected: the number is what lets it be found. */
    fun personalFailed(status: Int?, detail: String?) =
        if (status == null) SERVER_UNREACHABLE + (detail?.let { " ($it)" } ?: "")
        else Strings.fmt(R.string.personal_failed_status, status)

    fun andOthers(rest: Int) = Strings.plural(R.plurals.and_others_n, rest)

    fun finding(kind: String) = when (kind) {
        "ERRORS" -> Strings.get(R.string.finding_errors)
        "MISSING_METADATA" -> Strings.get(R.string.finding_missing_metadata)
        "DISREGARDED" -> Strings.get(R.string.finding_disregarded)
        "CONTRADICTIONS" -> Strings.get(R.string.finding_contradictions)
        "IDENTITY" -> Strings.get(R.string.finding_identity)
        "WITHOUT_METADATA" -> Strings.get(R.string.finding_without_metadata)
        "DUPLICATE_NUMBERS" -> Strings.get(R.string.finding_duplicate_numbers)
        "DUPLICATE_PAGES" -> Strings.get(R.string.finding_duplicate_pages)
        "DERIVED_ARCS" -> Strings.get(R.string.finding_derived_arcs)
        else -> kind
    }

    /** « Tome 2 · Artic Nation », « Chapitre 98 » : what a file is called under its series. */
    fun entryLabel(chapter: Boolean, number: Double?, title: String?): String {
        val numbered = number?.let { Strings.fmt(if (chapter) R.string.entry_chapter_n else R.string.entry_volume_n, numberWord(it)) }
        return listOfNotNull(numbered, title?.takeIf { it.isNotBlank() }).joinToString(" · ")
    }

    /** « 2 », not « 2.0 »; a half volume keeps its half, with the decimal mark of the language. */
    fun numberWord(number: Double): String =
        if (number == Math.rint(number)) number.toLong().toString()
        else number.toString().replace('.', java.text.DecimalFormatSymbols.getInstance(Strings.locale).decimalSeparator)

    fun pageOf(page: Int, count: Int) = Strings.fmt(R.string.page_of, page, count)
    val VOLUME_NOT_STARTED get() = Strings.get(R.string.volume_not_started)
    fun pageShort(label: String, page: Int, count: Int) = Strings.fmt(R.string.page_short, label, page, count)
    fun volumesCount(count: Int) = Noun.Volume.counted(count)

    fun pagesCount(count: Int) = Strings.plural(R.plurals.pages_n, count)

    fun showSeries(count: Int) = Strings.plural(R.plurals.show_series_n, count)
    fun seriesCount(count: Int) = Strings.plural(R.plurals.series_n, count)
    fun facetChip(label: String, count: Int) = "$label $count"
    fun searchTab(label: String, count: Int?) = if (count == null) label else "$label · $count"
    fun nothingMatches(query: String) = Strings.fmt(R.string.nothing_matches_query, query)
    fun approximateNote(query: String) = Strings.fmt(R.string.approximate_note, query)

    /** « Janvier »: the month, written in the language and standing alone. */
    fun monthName(month: Int): String =
        java.time.Month.of(month.coerceIn(1, 12))
            .getDisplayName(java.time.format.TextStyle.FULL_STANDALONE, Strings.locale)
            .replaceFirstChar { it.titlecase(Strings.locale) }

    fun nameTaken(name: String) = Strings.fmt(R.string.name_taken, name)

    fun tooManyTries(seconds: Int?) =
        Strings.fmt(R.string.too_many_tries, if (seconds == null) Strings.get(R.string.a_moment) else secondsWord(seconds))

    fun said(result: Linked): String? = when (result) {
        is Linked.Done -> null
        is Linked.NameTaken -> nameTaken(result.name)
        Linked.NameNotAccepted -> NAME_NOT_ACCEPTED
        Linked.NoLongerValid -> LINK_NO_LONGER_VALID
        is Linked.TooManyTries -> tooManyTries(result.seconds)
        Linked.WrongCertificate -> CERTIFICATE_MISMATCH
        Linked.NobodyAnswers -> NO_LIBRARY_ANSWERS
    }

    // Words that other files said in French on their own, now here to be translated.
    val SETTINGS_LANGUAGE: String get() = Strings.get(R.string.settings_language)
    val SETTINGS_LANGUAGE_HELP: String get() = Strings.get(R.string.settings_language_help)
    val LANGUAGE_SYSTEM: String get() = Strings.get(R.string.language_system)
    fun youSuffix(sort: String) = Strings.fmt(R.string.you_suffix, sort)
    fun statusWord(value: String): String = when (value) {
        "ongoing" -> Strings.get(R.string.status_ongoing)
        "completed" -> Strings.get(R.string.status_completed)
        "hiatus" -> Strings.get(R.string.status_hiatus)
        "cancelled" -> Strings.get(R.string.status_cancelled)
        else -> value
    }
    fun mediumOther() = Strings.get(R.string.medium_other)
    fun paletteName(id: String): String = Strings.get(
        when (id) {
            "terre-cuite" -> R.string.palette_terre_cuite
            "ocre" -> R.string.palette_ocre
            "rose-poudre" -> R.string.palette_rose_poudre
            "prune" -> R.string.palette_prune
            "lavande" -> R.string.palette_lavande
            "ardoise" -> R.string.palette_ardoise
            "brume" -> R.string.palette_brume
            else -> R.string.palette_sable
        },
    )
    /** The name of a language, in the language the person reads. */
    fun languageName(code: String): String {
        val tag = code.lowercase().substringBefore('-')
        val name = java.util.Locale.forLanguageTag(tag).getDisplayLanguage(Strings.locale)
        return if (name.isEmpty() || name.equals(tag, ignoreCase = true)) code else name.replaceFirstChar { it.titlecase(Strings.locale) }
    }

    // The reader.
    val READER_SETTINGS: String get() = Strings.get(R.string.reader_settings)
    val READER_SETTINGS_NOTE: String get() = Strings.get(R.string.reader_settings_note)
    val READER_FOR_SERIES: String get() = Strings.get(R.string.reader_for_series)
    val READER_ON_DEVICE: String get() = Strings.get(R.string.reader_on_device)
    val READER_FIT_NOTE: String get() = Strings.get(R.string.reader_fit_note)
    val READER_START: String get() = Strings.get(R.string.reader_start)
    val READER_PREV_CHAPTER: String get() = Strings.get(R.string.reader_prev_chapter)
    val READER_NEXT_CHAPTER: String get() = Strings.get(R.string.reader_next_chapter)
    val READER_END: String get() = Strings.get(R.string.reader_end)
    val READER_PAGE_FAILED: String get() = Strings.get(R.string.reader_page_failed)
    val READER_BOOK_FAILED: String get() = Strings.get(R.string.reader_book_failed)
    val READER_BOOK_FAILED_HELP: String get() = Strings.get(R.string.reader_book_failed_help)
    val READER_DONE: String get() = Strings.get(R.string.reader_done)
    val READER_NEXT_OTHER: String get() = Strings.get(R.string.reader_next_other)
    val READER_READ_NEXT: String get() = Strings.get(R.string.reader_read_next)
    val READER_LAST_VOLUME: String get() = Strings.get(R.string.reader_last_volume)
    val READER_BACK_SERIES: String get() = Strings.get(R.string.reader_back_series)
    val READER_STAY: String get() = Strings.get(R.string.reader_stay)
    val READER_AUTO_SCROLL: String get() = Strings.get(R.string.reader_auto_scroll)
    val READER_LAST_CHAPTER: String get() = Strings.get(R.string.reader_last_chapter)
    val READER_SCROLLING: String get() = Strings.get(R.string.reader_scrolling)
    val READER_SENSITIVITY: String get() = Strings.get(R.string.reader_sensitivity)
    val READER_SENS_GENTLE: String get() = Strings.get(R.string.reader_sens_gentle)
    val READER_SENS_LIVELY: String get() = Strings.get(R.string.reader_sens_lively)
    val READER_SPEED_SLOW: String get() = Strings.get(R.string.reader_speed_slow)
    val READER_SPEED_FAST: String get() = Strings.get(R.string.reader_speed_fast)
    val READER_CONTROLS: String get() = Strings.get(R.string.reader_controls)
    val READER_CTL_DISCREET: String get() = Strings.get(R.string.reader_ctl_discreet)
    val READER_CTL_UP: String get() = Strings.get(R.string.reader_ctl_up)
    val READER_CTL_CLICK: String get() = Strings.get(R.string.reader_ctl_click)
    val READER_CTL_DISCREET_HINT: String get() = Strings.get(R.string.reader_ctl_discreet_hint)
    val READER_CTL_UP_HINT: String get() = Strings.get(R.string.reader_ctl_up_hint)
    val READER_CTL_CLICK_HINT: String get() = Strings.get(R.string.reader_ctl_click_hint)
    val READER_AT_REST: String get() = Strings.get(R.string.reader_at_rest)
    fun coverWord(chapter: Boolean) = Strings.get(if (chapter) R.string.cover_word_chapter else R.string.cover_word_volume)
    fun readerNextLabel(chapter: Boolean) = Strings.get(if (chapter) R.string.reader_next_chapter_label else R.string.reader_next_volume_label)
    fun readerDirectionNote(word: String) = Strings.fmt(R.string.reader_direction_note, word)
    fun readerPageFailedHelp(page: Int) = Strings.fmt(R.string.reader_page_failed_help, page)
    fun readerDone(chapter: Boolean, number: Double?) = if (number == null) READER_DONE else Strings.fmt(if (chapter) R.string.reader_chapter_done else R.string.reader_volume_done, numberWord(number))
    fun readerNextUp(chapter: Boolean, number: Double?) = if (number == null) READER_NEXT_OTHER else Strings.fmt(if (chapter) R.string.reader_next_chapter_up else R.string.reader_next_volume, numberWord(number))
    fun readerReadNext(chapter: Boolean, number: Double?) = if (number == null) READER_READ_NEXT else Strings.fmt(if (chapter) R.string.reader_read_chapter else R.string.reader_read_volume, numberWord(number))
    fun readerScrub(chapter: String, page: Int) = Strings.fmt(R.string.reader_scrub, chapter, page)
    fun readerStripOf(count: Int) = Strings.fmt(R.string.reader_strip_of, count)
    fun readerNextIn(seconds: Int) = Strings.fmt(R.string.reader_next_in, seconds)
}
