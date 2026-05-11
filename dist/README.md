# Sonividens — Prebuilt Windows binary

`sonividens.exe` is the signed Windows release. Double-click to run.

## Running

The binary loads its fragment shaders from `assets/shaders/` relative to the
project root. From this folder, the shader loader walks up to the parent
directory automatically, so as long as the parent directory contains the
`assets/` folder shipped with this repository, the app will find its shaders.

If you copy the exe elsewhere, copy the `assets/` folder alongside it.

## Code signing

The binary is signed with a self-signed certificate (`CN=SonividensDev`). Windows
SmartScreen will show a "Windows protected your PC" dialog the first time you
run it — click **More info** → **Run anyway**. Smart App Control (Windows 11
Home/Pro) blocks self-signed binaries with no override; if that's enforced on
your machine, see the project README for build-from-source instructions.

## Verifying the signature

```powershell
Get-AuthenticodeSignature .\sonividens.exe | Format-List Status,SignerCertificate
```

Should report `Status : Valid` and the signer thumbprint
`2140DD956C7526A8E876C9FFA0B28BAFD2597A3F`.

## Controls

Once running:

| Key                  | Action                                         |
|----------------------|------------------------------------------------|
| ← / →                | Previous / next visualisation                  |
| R                    | Random visualisation                           |
| ↑ / ↓                | Audio sensitivity up / down                    |
| Q / E                | Window opacity down / up                       |
| B                    | Toggle background (transparent on the desktop) |
| W                    | Toggle widget (borderless) mode                |
| F5                   | Jump to Earth sphere                           |
| Left/Right mouse drag| Rotate the audio sphere (with momentum)        |
| Drag top strip       | Move the window (borderless mode)              |
