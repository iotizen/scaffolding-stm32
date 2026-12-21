# CMake Presets JSON schema

`CMakePresets.schema.json` adalah salinan schema resmi dari CMake 4.1.1 yang
terpasang di mesin ini:

```
C:\Users\skrip\AppData\Local\Android\Sdk\cmake\4.0.2\share\cmake-4.1\Help\manual\presets\schema.json
```

Disalin ke repo supaya VS Code bisa memvalidasi `CMakePresets.json` **tanpa
mengunduh schema remote** (yang bisa ditolak sebagai "untrusted" oleh
`json.schemaDownload.trustedDomains`). Schema lokal tidak terkena pembatasan
Workspace Trust.

Schema ini mendukung preset schema versi 1–10, field `$schema`, dan `include`
(sejak v4). Preset di repo memakai `version: 9`.

Cara pakai di file preset:

- `CMakePresets.json` (root): `"./cmake/schemas/CMakePresets.schema.json"`
- `apps/<nama>/CMakePresets.json`: `"../../cmake/schemas/CMakePresets.schema.json"`

Saat versi CMake toolchain berubah, salin ulang schema dari instalasi CMake
yang baru ke file ini.
