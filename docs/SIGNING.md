# Code signing and notarization

## Current state

The GitHub Actions builds are **not** signed with a developer certificate, because no certificate is configured in this repository:

- **macOS:** the app, the VST3 and the DMG are **ad-hoc signed** with the hardened-runtime entitlements in `installer/macos/Metalidim.entitlements`. They are **not notarized**. Gatekeeper warns on first launch: right-click > *Open* (or run `xattr -dr com.apple.quarantine /Applications/Metalidim.app`).
- **Windows:** the installer and binaries are **unsigned**. SmartScreen shows *Windows protected your PC*; choose *More info > Run anyway*.

## Turning on signing

The workflows sign automatically once these repository secrets exist (*Settings > Secrets and variables > Actions*).

### macOS: Developer ID and notarization

You need an Apple Developer Program membership ($99/year).

| Secret | Value |
|---|---|
| `MACOS_CERTIFICATE_P12` | Your *Developer ID Application* certificate and private key exported from Keychain Access as .p12, base64-encoded (`base64 -i cert.p12 \| pbcopy`) |
| `MACOS_CERTIFICATE_PASSWORD` | The .p12 export password |
| `MACOS_SIGN_IDENTITY` | For example `Developer ID Application: Your Name (TEAMID1234)` |
| `APPLE_ID` | Your Apple ID e-mail |
| `APPLE_TEAM_ID` | Your 10-character team ID |
| `APPLE_APP_PASSWORD` | An app-specific password from appleid.apple.com |

With these set, `macos-dmg.yml` does the following:

1. Signs the app and the VST3 with the hardened runtime and a timestamp.
2. Signs the DMG.
3. Submits the DMG with `notarytool` and waits for the result.
4. Staples the ticket and validates it.

### Windows: Authenticode

| Secret | Value |
|---|---|
| `WINDOWS_CERTIFICATE_PFX` | A code-signing certificate (.pfx), base64-encoded (`[Convert]::ToBase64String([IO.File]::ReadAllBytes("cert.pfx"))`) |
| `WINDOWS_CERTIFICATE_PASSWORD` | Its password |

With these set, `windows-installer.yml` signs `Metalidim.exe`, the VST3 binary and the installer with SHA-256 and an RFC 3161 timestamp.

Certificates whose keys live only on hardware tokens or in cloud HSMs cannot be exported as .pfx. Those need a signing service instead (for example Azure Trusted Signing): replace the `signtool` steps with that service's action.
