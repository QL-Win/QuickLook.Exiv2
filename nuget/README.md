# QuickLook.Exiv2

This build is based on the upstream Exiv2 `main` branch at commit
[`fcddf7784145f49a17a9bc0946877f732a0020ba`](https://github.com/Exiv2/exiv2/commit/fcddf7784145f49a17a9bc0946877f732a0020ba).

This package supplies the native Windows x64 `exiv2.dll` used by QuickLook ImageViewer.
Use an x64 process. The package copies the DLL beside a .NET Framework application.
Modern .NET resolves the native asset through its runtime identifier.

```sh
dotnet add package QuickLook.Exiv2
```

Call the C exports using P/Invoke with `CallingConvention.Cdecl` and UTF-16 file paths.

- `GetOrientation` returns an EXIF orientation from 1 to 8.
- `GetExif` returns the UTF-8 byte count for the metadata XML. Reserve one extra byte for the trailing NUL.
- `GetThumbnail` returns the embedded preview size in bytes.

For the last two functions, pass a null buffer first to query the size. A negative result indicates failure.
Keep the input file unchanged between the size query and the read.

[Source and build instructions](https://github.com/QL-Win/QuickLook.Exiv2)
