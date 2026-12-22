import ctypes
from pathlib import Path


def loaded_runtime_paths(pid):
    """Inspect only our child process; prove app-local runtime resolution."""
    from ctypes import wintypes
    kernel=ctypes.WinDLL('kernel32',use_last_error=True)
    psapi=ctypes.WinDLL('psapi',use_last_error=True)
    kernel.OpenProcess.argtypes=[wintypes.DWORD,wintypes.BOOL,wintypes.DWORD]
    kernel.OpenProcess.restype=wintypes.HANDLE
    kernel.CloseHandle.argtypes=[wintypes.HANDLE]
    psapi.EnumProcessModulesEx.argtypes=[wintypes.HANDLE,ctypes.POINTER(wintypes.HMODULE),wintypes.DWORD,ctypes.POINTER(wintypes.DWORD),wintypes.DWORD]
    psapi.GetModuleFileNameExW.argtypes=[wintypes.HANDLE,wintypes.HMODULE,wintypes.LPWSTR,wintypes.DWORD]
    process=kernel.OpenProcess(0x0400|0x0010,False,pid)
    if not process:raise ctypes.WinError(ctypes.get_last_error())
    try:
        modules=(wintypes.HMODULE*4096)();needed=wintypes.DWORD()
        if not psapi.EnumProcessModulesEx(process,modules,ctypes.sizeof(modules),ctypes.byref(needed),3):
            raise ctypes.WinError(ctypes.get_last_error())
        if needed.value>ctypes.sizeof(modules):raise RuntimeError('Module inspection bound exceeded')
        names={'vcomp140.dll','cudart64_13.dll','cublas64_13.dll','cublaslt64_13.dll'}
        result={}
        for module in modules[:needed.value//ctypes.sizeof(wintypes.HMODULE)]:
            path=ctypes.create_unicode_buffer(32768)
            if not psapi.GetModuleFileNameExW(process,module,path,len(path)):
                raise ctypes.WinError(ctypes.get_last_error())
            name=Path(path.value).name.lower()
            if name in names:result[name]=Path(path.value).resolve()
        return result
    finally:kernel.CloseHandle(process)
