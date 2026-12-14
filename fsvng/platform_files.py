"""Platform-aware non-following regular file opens."""
import os
import stat

def is_reparse(st):
    return bool(getattr(st, 'st_file_attributes', 0) &
                getattr(stat, 'FILE_ATTRIBUTE_REPARSE_POINT', 0x400))

def open_fd(path):
    if os.name != 'nt':
        return os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    # Open the final component itself rather than following NTFS reparse points.
    import ctypes as c
    from ctypes import wintypes as w
    import msvcrt
    k = c.WinDLL('kernel32', use_last_error=True)
    k.CreateFileW.argtypes = [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID,
                             w.DWORD, w.DWORD, w.HANDLE]
    k.CreateFileW.restype = w.HANDLE
    k.CloseHandle.argtypes = [w.HANDLE]
    k.CloseHandle.restype = w.BOOL
    k.GetFileType.argtypes = [w.HANDLE]
    k.GetFileType.restype = w.DWORD
    k.GetFileInformationByHandleEx.argtypes = [w.HANDLE, c.c_int, w.LPVOID, w.DWORD]
    k.GetFileInformationByHandleEx.restype = w.BOOL
    class TagInfo(c.Structure):
        _fields_ = [('attributes', w.DWORD), ('tag', w.DWORD)]
    p = os.path.abspath(os.fspath(path))
    if not p.startswith('\\\\?\\') and not p.startswith('\\\\.\\'):
        p = ('\\\\?\\UNC\\' + p[2:]) if p.startswith('\\\\') else ('\\\\?\\' + p)
    # GENERIC_READ, share read/write/delete, OPEN_EXISTING,
    # FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS.
    h = k.CreateFileW(p, 0x80000000, 7, None, 3, 0x02200000, None)
    if h == c.c_void_p(-1).value:
        raise c.WinError(c.get_last_error())
    try:
        if k.GetFileType(h) != 1:
            raise ValueError('Not a regular disk file')
        info = TagInfo()
        if not k.GetFileInformationByHandleEx(h, 9, c.byref(info), c.sizeof(info)):
            raise c.WinError(c.get_last_error())
        if info.attributes & (0x400 | 0x10):
            raise OSError('Reparse points and directories cannot be previewed')
        fd = msvcrt.open_osfhandle(h, os.O_RDONLY | os.O_BINARY)
    except BaseException:
        k.CloseHandle(h)
        raise
    return fd
