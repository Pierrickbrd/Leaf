//! Folders and files only the account that runs the server can open, and the free space of a
//! disk: the four things the server asked of POSIX directly, said once for both systems.
//!
//! On Linux, a mode: `0700` for a folder, `0600` for a file, whatever umask the service runs
//! under (its unit sets 0002, which would let a group read a key file's neighbours). On
//! Windows, mode bits mean nothing, and a new file takes the access list of its folder, which
//! under `%ProgramData%` lets every local user read. Each folder and file made here is given a
//! *protected* list instead — no entry inherited from above — naming the system, the
//! administrators and the account that runs this process: the service runs as the system,
//! and the commands that change its index run from an administrator's terminal, so both must
//! still open what the other wrote, and nobody else may.
//!
//! **Made with that list, not given it afterwards.** Created first and closed second, a file
//! spent a moment under its folder's list, readable by anyone who opened it then and kept the
//! handle. On Windows the list is handed to the call that creates the file or folder, and a
//! name already there as a link is opened as the link, never followed.

use std::fs::File;
use std::io;
use std::path::Path;

/// How [`open`] treats a file that is already there.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Mode {
    /// Refused: a file already at this name, left behind or planted, is not ours.
    New,
    /// Emptied and written from the start.
    Replace,
    /// Opened as it is, for reading and writing (a lock).
    Keep,
    /// Written at its end (a log).
    Append,
}

/// Makes `path`, which must not exist yet: a folder already there, left behind or planted at a
/// predictable name, is not ours to write into.
pub fn create_dir(path: &Path) -> io::Result<()> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::DirBuilderExt;
        std::fs::DirBuilder::new().mode(0o700).create(path)
    }
    #[cfg(windows)]
    {
        windows::create_dir(path)
    }
}

/// Makes `path` and the folders above it that are not there yet, each one private. Folders
/// that exist are left as they are.
pub fn create_dir_all(path: &Path) -> io::Result<()> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::DirBuilderExt;
        std::fs::DirBuilder::new()
            .recursive(true)
            .mode(0o700)
            .create(path)
    }
    #[cfg(windows)]
    {
        let missing: Vec<&Path> = path.ancestors().take_while(|p| !p.exists()).collect();
        for folder in missing.into_iter().rev() {
            match windows::create_dir(folder) {
                Ok(()) => {}
                Err(e) if e.kind() == io::ErrorKind::AlreadyExists && folder.is_dir() => {}
                Err(e) => return Err(e),
            }
        }
        Ok(())
    }
}

/// Opens `path` for writing, private to this account: made so when the call creates it, and
/// closed to everybody else before this returns when it was already there.
pub fn open(path: &Path, mode: Mode) -> io::Result<File> {
    #[cfg(unix)]
    {
        use std::os::unix::fs::OpenOptionsExt;
        let mut options = std::fs::OpenOptions::new();
        options.mode(0o600);
        match mode {
            Mode::New => options.write(true).create_new(true),
            Mode::Replace => options.write(true).create(true).truncate(true),
            Mode::Keep => options.read(true).write(true).create(true).truncate(false),
            Mode::Append => options.append(true).create(true),
        };
        options.open(path)
    }
    #[cfg(windows)]
    {
        windows::open(path, mode)
    }
}

/// Closes an existing file to everybody but this account, the system and the
/// administrators: what [`open`] does to a file it creates, for one opened in place.
#[cfg(windows)]
pub fn restrict_file(path: &Path) -> io::Result<()> {
    windows::restrict(path, false)
}

/// What the service may make of a file it reads its settings from.
#[cfg(windows)]
#[derive(Debug, PartialEq, Eq)]
pub enum Trusted {
    /// Nothing at that name.
    Missing,
    /// Somebody other than the system or the administrators could have written it, or it is a
    /// link to somewhere else: not read.
    Refused,
    /// Its text, read through the very handle whose owner and list were checked.
    Read(String),
}

/// Whether the folder at `path` can be trusted with what the service keeps in it: owned by the
/// system or the administrators, letting nobody else in, and not a link. Checked through one
/// handle opened on the folder itself, so the name is not resolved twice. A folder any local
/// user made — `%ProgramData%` lets them make one — fails.
#[cfg(windows)]
pub fn trusted_folder(path: &Path) -> io::Result<bool> {
    windows::trusted_folder(path)
}

/// The text of the file at `path` if the service can trust it, by the rule of
/// [`trusted_folder`], checked and read through one handle.
#[cfg(windows)]
pub fn read_trusted(path: &Path) -> io::Result<Trusted> {
    windows::read_trusted(path)
}

/// Free bytes this account may write where `folder` is, or where its nearest parent that
/// exists is.
pub fn free_bytes(folder: &Path) -> io::Result<u64> {
    let mut at = folder;
    while !at.exists() {
        at = at
            .parent()
            .ok_or_else(|| io::Error::new(io::ErrorKind::NotFound, "no folder to measure"))?;
    }
    #[cfg(unix)]
    {
        use std::os::unix::ffi::OsStrExt;
        let path = std::ffi::CString::new(at.as_os_str().as_bytes())?;
        let mut stat = std::mem::MaybeUninit::<libc::statvfs>::zeroed();
        // SAFETY: `path` is a NUL-terminated string that outlives the call, and `stat` is a
        // buffer of the size the call writes into.
        let rc = unsafe { libc::statvfs(path.as_ptr(), stat.as_mut_ptr()) };
        if rc != 0 {
            return Err(io::Error::last_os_error());
        }
        // SAFETY: the call succeeded, so it filled the buffer.
        let stat = unsafe { stat.assume_init() };
        // `u64` on Linux, `u32` where `statvfs` counts blocks in fewer bits.
        #[allow(clippy::useless_conversion)]
        Ok(u64::from(stat.f_bavail).saturating_mul(u64::from(stat.f_frsize)))
    }
    #[cfg(windows)]
    {
        windows::free_bytes(at)
    }
}

#[cfg(windows)]
mod windows {
    use std::fs::File;
    use std::io;
    use std::os::windows::ffi::OsStrExt;
    use std::os::windows::io::{AsRawHandle, FromRawHandle};
    use std::path::Path;

    use windows_sys::Win32::Foundation::{
        CloseHandle, GetLastError, LocalFree, ERROR_ALREADY_EXISTS, GENERIC_READ, GENERIC_WRITE,
        HANDLE, INVALID_HANDLE_VALUE,
    };
    use windows_sys::Win32::Security::Authorization::{
        ConvertSecurityDescriptorToStringSecurityDescriptorW, ConvertSidToStringSidW,
        ConvertStringSecurityDescriptorToSecurityDescriptorW, GetSecurityInfo, SetSecurityInfo,
        SDDL_REVISION_1, SE_FILE_OBJECT,
    };
    use windows_sys::Win32::Security::{
        GetSecurityDescriptorDacl, GetTokenInformation, TokenUser, ACL, DACL_SECURITY_INFORMATION,
        OWNER_SECURITY_INFORMATION, PROTECTED_DACL_SECURITY_INFORMATION, PSECURITY_DESCRIPTOR,
        SECURITY_ATTRIBUTES, TOKEN_QUERY, TOKEN_USER,
    };
    use windows_sys::Win32::Storage::FileSystem::{
        CreateDirectoryW, CreateFileW, GetDiskFreeSpaceExW, GetFileInformationByHandle,
        BY_HANDLE_FILE_INFORMATION, CREATE_ALWAYS, CREATE_NEW, FILE_ATTRIBUTE_DIRECTORY,
        FILE_ATTRIBUTE_NORMAL, FILE_ATTRIBUTE_REPARSE_POINT, FILE_FLAG_BACKUP_SEMANTICS,
        FILE_FLAG_OPEN_REPARSE_POINT, FILE_READ_ATTRIBUTES, FILE_SHARE_DELETE, FILE_SHARE_READ,
        FILE_SHARE_WRITE, OPEN_ALWAYS, OPEN_EXISTING, READ_CONTROL, WRITE_DAC,
    };
    use windows_sys::Win32::System::Threading::{GetCurrentProcess, OpenProcessToken};

    use super::{Mode, Trusted};

    fn wide(path: &Path) -> Vec<u16> {
        path.as_os_str().encode_wide().chain(Some(0)).collect()
    }

    /// Memory Windows allocated with `LocalAlloc` and handed over, freed once.
    struct Local(*mut core::ffi::c_void);

    impl Drop for Local {
        fn drop(&mut self) {
            if !self.0.is_null() {
                // SAFETY: allocated by the call that filled it, and freed nowhere else.
                unsafe { LocalFree(self.0) };
            }
        }
    }

    /// A NUL-terminated UTF-16 string Windows allocated, as a `String`.
    ///
    /// # Safety
    /// `text` points at a NUL-terminated UTF-16 string.
    unsafe fn text_of(text: *const u16) -> String {
        let mut length = 0;
        // SAFETY: the caller's promise; the loop stops at the NUL.
        while unsafe { *text.add(length) } != 0 {
            length += 1;
        }
        // SAFETY: `length` units were just read.
        String::from_utf16_lossy(unsafe { std::slice::from_raw_parts(text, length) })
    }

    /// The account this process runs as, as an SDDL SID: `S-1-5-18` for the service.
    fn this_account() -> io::Result<String> {
        // SAFETY: the token is opened, read into a buffer sized by the first call, and closed;
        // the string the conversion allocates is freed by `Local`.
        unsafe {
            let mut token: HANDLE = std::ptr::null_mut();
            if OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &mut token) == 0 {
                return Err(io::Error::last_os_error());
            }
            let mut size = 0u32;
            GetTokenInformation(token, TokenUser, std::ptr::null_mut(), 0, &mut size);
            let mut buffer = vec![0u64; (size as usize).div_ceil(8)];
            let read = GetTokenInformation(
                token,
                TokenUser,
                buffer.as_mut_ptr().cast(),
                size,
                &mut size,
            );
            let error = io::Error::last_os_error();
            CloseHandle(token);
            if read == 0 {
                return Err(error);
            }
            let user = &*(buffer.as_ptr() as *const TOKEN_USER);
            let mut text: *mut u16 = std::ptr::null_mut();
            if ConvertSidToStringSidW(user.User.Sid, &mut text) == 0 {
                return Err(io::Error::last_os_error());
            }
            let text = Local(text.cast());
            Ok(text_of(text.0 as *const u16))
        }
    }

    /// Full control to the system (SY), the administrators (BA) and this process's account,
    /// and to nobody else; `P` stops the parent's entries from being inherited. A folder passes
    /// the same entries on to what is made inside it (OICI).
    fn descriptor(folder: bool) -> io::Result<Local> {
        let me = this_account()?;
        let flags = if folder { "OICI" } else { "" };
        let sddl = format!("D:P(A;{flags};FA;;;SY)(A;{flags};FA;;;BA)(A;{flags};FA;;;{me})");
        let sddl: Vec<u16> = sddl.encode_utf16().chain(Some(0)).collect();
        let mut made: PSECURITY_DESCRIPTOR = std::ptr::null_mut();
        // SAFETY: `sddl` is NUL-terminated and outlives the call, which allocates the
        // descriptor it hands back; `Local` frees it.
        let ok = unsafe {
            ConvertStringSecurityDescriptorToSecurityDescriptorW(
                sddl.as_ptr(),
                SDDL_REVISION_1,
                &mut made,
                std::ptr::null_mut(),
            )
        };
        if ok == 0 {
            return Err(io::Error::last_os_error());
        }
        Ok(Local(made))
    }

    /// The handle's file is a plain one: not a link, a junction or another reparse point, and
    /// for a file, not a second name of a file elsewhere (a hard link), whose list would be
    /// the one rewritten.
    fn plain(handle: HANDLE, folder: bool) -> io::Result<()> {
        // SAFETY: a zeroed structure the call fills, on a live handle.
        let mut facts: BY_HANDLE_FILE_INFORMATION = unsafe { std::mem::zeroed() };
        if unsafe { GetFileInformationByHandle(handle, &mut facts) } == 0 {
            return Err(io::Error::last_os_error());
        }
        let refused = |why: &str| Err(io::Error::new(io::ErrorKind::InvalidInput, why.to_string()));
        if facts.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT != 0 {
            return refused("a link stands at this name");
        }
        if (facts.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY != 0) != folder {
            return refused("not the kind of entry expected at this name");
        }
        if !folder && facts.nNumberOfLinks > 1 {
            return refused("this file has another name elsewhere");
        }
        Ok(())
    }

    /// The protected list set through `handle`, which was opened with `WRITE_DAC`.
    fn set_list(handle: HANDLE, folder: bool) -> io::Result<()> {
        let descriptor = descriptor(folder)?;
        let mut present = 0;
        let mut defaulted = 0;
        let mut dacl: *mut ACL = std::ptr::null_mut();
        // SAFETY: `descriptor` is live for both calls; the list is read out of it, not copied.
        unsafe {
            if GetSecurityDescriptorDacl(descriptor.0, &mut present, &mut dacl, &mut defaulted) == 0
            {
                return Err(io::Error::last_os_error());
            }
            let code = SetSecurityInfo(
                handle,
                SE_FILE_OBJECT,
                DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION,
                std::ptr::null_mut(),
                std::ptr::null_mut(),
                dacl,
                std::ptr::null(),
            );
            if code != 0 {
                return Err(io::Error::from_raw_os_error(code as i32));
            }
        }
        Ok(())
    }

    /// Opens what is at `path` itself, never what a link there points to.
    fn open_raw(
        path: &Path,
        access: u32,
        disposition: u32,
        folder: bool,
        attributes: Option<&SECURITY_ATTRIBUTES>,
    ) -> io::Result<(File, bool)> {
        let name = wide(path);
        // What `plain` reads of every handle it is given.
        let access = access | FILE_READ_ATTRIBUTES;
        let flags = FILE_FLAG_OPEN_REPARSE_POINT
            | if folder {
                FILE_FLAG_BACKUP_SEMANTICS
            } else {
                FILE_ATTRIBUTE_NORMAL
            };
        // SAFETY: `name` is NUL-terminated, the attributes when given point at a live
        // descriptor, and the handle returned is owned by the `File` made from it at once.
        // The sharing is std's own: a key file is renamed into place while it is still open.
        let (handle, existed) = unsafe {
            let handle = CreateFileW(
                name.as_ptr(),
                access,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                attributes.map_or(std::ptr::null(), |a| a as *const _),
                disposition,
                flags,
                std::ptr::null_mut(),
            );
            (handle, GetLastError() == ERROR_ALREADY_EXISTS)
        };
        if handle == INVALID_HANDLE_VALUE {
            return Err(io::Error::last_os_error());
        }
        // SAFETY: a valid handle, owned by nothing else.
        Ok((unsafe { File::from_raw_handle(handle as _) }, existed))
    }

    pub fn create_dir(path: &Path) -> io::Result<()> {
        let descriptor = descriptor(true)?;
        let attributes = SECURITY_ATTRIBUTES {
            nLength: std::mem::size_of::<SECURITY_ATTRIBUTES>() as u32,
            lpSecurityDescriptor: descriptor.0,
            bInheritHandle: 0,
        };
        let name = wide(path);
        // SAFETY: `name` is NUL-terminated and the attributes point at a live descriptor.
        if unsafe { CreateDirectoryW(name.as_ptr(), &attributes) } == 0 {
            return Err(io::Error::last_os_error());
        }
        Ok(())
    }

    pub fn open(path: &Path, mode: Mode) -> io::Result<File> {
        use std::io::Seek;
        let descriptor = descriptor(false)?;
        let attributes = SECURITY_ATTRIBUTES {
            nLength: std::mem::size_of::<SECURITY_ATTRIBUTES>() as u32,
            lpSecurityDescriptor: descriptor.0,
            bInheritHandle: 0,
        };
        let (access, disposition) = match mode {
            Mode::New => (GENERIC_WRITE, CREATE_NEW),
            Mode::Replace => (GENERIC_WRITE, CREATE_ALWAYS),
            Mode::Keep => (GENERIC_READ | GENERIC_WRITE, OPEN_ALWAYS),
            Mode::Append => (GENERIC_WRITE, OPEN_ALWAYS),
        };
        let (mut file, existed) = open_raw(
            path,
            access | READ_CONTROL | WRITE_DAC,
            disposition,
            false,
            Some(&attributes),
        )?;
        plain(file.as_raw_handle() as HANDLE, false)?;
        // Windows applies the list only to a file it creates: one already there keeps its
        // own until it is set here, through the handle, before anything is written into it.
        if existed {
            set_list(file.as_raw_handle() as HANDLE, false)?;
        }
        if mode == Mode::Append {
            file.seek(io::SeekFrom::End(0))?;
        }
        Ok(file)
    }

    pub fn restrict(path: &Path, folder: bool) -> io::Result<()> {
        let (held, _) = open_raw(path, READ_CONTROL | WRITE_DAC, OPEN_EXISTING, folder, None)?;
        plain(held.as_raw_handle() as HANDLE, folder)?;
        set_list(held.as_raw_handle() as HANDLE, folder)
    }

    /// The owner and the access list of the open file, as SDDL: `O:SYD:P(A;…;SY)…`.
    fn sddl_of(handle: HANDLE) -> io::Result<String> {
        let mut held: PSECURITY_DESCRIPTOR = std::ptr::null_mut();
        let what = OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION;
        // SAFETY: a live handle opened with READ_CONTROL; the descriptor the call allocates is
        // freed by `Local`, as is the string made from it.
        unsafe {
            let code = GetSecurityInfo(
                handle,
                SE_FILE_OBJECT,
                what,
                std::ptr::null_mut(),
                std::ptr::null_mut(),
                std::ptr::null_mut(),
                std::ptr::null_mut(),
                &mut held,
            );
            if code != 0 {
                return Err(io::Error::from_raw_os_error(code as i32));
            }
            let held = Local(held);
            let mut text: *mut u16 = std::ptr::null_mut();
            if ConvertSecurityDescriptorToStringSecurityDescriptorW(
                held.0,
                SDDL_REVISION_1,
                what,
                &mut text,
                std::ptr::null_mut(),
            ) == 0
            {
                return Err(io::Error::last_os_error());
            }
            let text = Local(text.cast());
            Ok(text_of(text.0 as *const u16))
        }
    }

    pub fn trusted_folder(path: &Path) -> io::Result<bool> {
        let (held, _) = open_raw(path, READ_CONTROL, OPEN_EXISTING, true, None)?;
        if plain(held.as_raw_handle() as HANDLE, true).is_err() {
            return Ok(false);
        }
        Ok(trusted_sddl(&sddl_of(held.as_raw_handle() as HANDLE)?))
    }

    pub fn read_trusted(path: &Path) -> io::Result<Trusted> {
        use std::io::Read;
        let (mut held, _) = match open_raw(
            path,
            GENERIC_READ | READ_CONTROL,
            OPEN_EXISTING,
            false,
            None,
        ) {
            Ok(opened) => opened,
            Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(Trusted::Missing),
            Err(e) => return Err(e),
        };
        let handle = held.as_raw_handle() as HANDLE;
        if plain(handle, false).is_err() || !trusted_sddl(&sddl_of(handle)?) {
            return Ok(Trusted::Refused);
        }
        let mut text = String::new();
        held.read_to_string(&mut text)?;
        Ok(Trusted::Read(text))
    }

    /// The rule of [`trusted_folder`], on the text: owner SY or BA, and every entry that allows
    /// anything for SY, BA or the owner-rights SID (OW) and nobody else. Inherited or not: a
    /// file inheriting from a folder that passes this passes it too, while a folder still
    /// inheriting `%ProgramData%`'s list fails on the users (BU) it lets in.
    pub(super) fn trusted_sddl(sddl: &str) -> bool {
        let Some(rest) = sddl.strip_prefix("O:") else {
            return false;
        };
        let Some((owner, dacl)) = rest.split_once("D:") else {
            return false;
        };
        if !matches!(owner, "SY" | "BA") {
            return false;
        }
        // The flags (`P`, `AI`, `AR`) before the first entry say nothing about who.
        let Some(start) = dacl.find('(') else {
            return false;
        };
        dacl[start..]
            .split(')')
            .filter(|e| !e.is_empty())
            .all(|entry| {
                let fields: Vec<&str> = entry.trim_start_matches('(').split(';').collect();
                fields.len() == 6 && (fields[0] != "A" || matches!(fields[5], "SY" | "BA" | "OW"))
            })
    }

    pub fn free_bytes(at: &Path) -> io::Result<u64> {
        let name = wide(at);
        let mut free = 0u64;
        // SAFETY: `name` is NUL-terminated; the two totals the call may also fill are not
        // asked for.
        let ok = unsafe {
            GetDiskFreeSpaceExW(
                name.as_ptr(),
                &mut free,
                std::ptr::null_mut(),
                std::ptr::null_mut(),
            )
        };
        if ok == 0 {
            return Err(io::Error::last_os_error());
        }
        Ok(free)
    }
}

#[cfg(all(test, windows))]
mod tests {
    use super::windows::trusted_sddl;

    #[test]
    fn a_folder_the_installer_closed_is_trusted() {
        assert!(trusted_sddl("O:SYD:PAI(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)"));
        assert!(trusted_sddl("O:BAD:AI(A;ID;FA;;;SY)(A;ID;FA;;;BA)"));
    }

    #[test]
    fn a_folder_a_user_made_in_program_data_is_not() {
        // Owned by the user who made it.
        let user = "S-1-5-21-1-2-3-1001";
        assert!(!trusted_sddl(&format!(
            "O:{user}D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)"
        )));
        // Still inheriting %ProgramData%'s list, which lets the users (BU) in.
        assert!(!trusted_sddl(
            "O:SYD:AI(A;OICIID;FA;;;SY)(A;OICIID;FA;;;BA)(A;OICIID;0x1200a9;;;BU)"
        ));
        // An entry for that user, kept by a folder closed afterwards.
        assert!(!trusted_sddl(&format!(
            "O:SYD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;{user})"
        )));
    }

    #[test]
    fn what_cannot_be_read_is_not_trusted() {
        assert!(!trusted_sddl(""));
        assert!(!trusted_sddl("D:P(A;;FA;;;SY)"));
        assert!(!trusted_sddl("O:SY"));
    }
}
