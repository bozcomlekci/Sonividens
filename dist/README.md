# Sonividens — Prebuilt Windows binary

`Sonividens-Portable.zip` contains the signed Windows release and all required shader assets.

## Running

Extract the `.zip` archive completely. The output will look like this:

```
Sonividens/
  assets/
    shaders/
      ...
  sonividens.exe
```

Double-click `sonividens.exe` to run. The binary loads its fragment shaders from `assets/shaders/` relative to its current directory.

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
| Left/Right mouse drag| Rotate the audio sphere or 3D fractal (with momentum) |
| Drag top strip       | Move the window (borderless mode)              |
