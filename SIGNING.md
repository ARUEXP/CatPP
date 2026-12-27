# Code signing via SignPath Foundation (free for open source)

CatPP is MIT-licensed and public, so it qualifies for **free Authenticode
signing from the SignPath Foundation**. Signed downloads show publisher
**"SignPath Foundation"** instead of the "Unknown Publisher" security
warning. The certificate lives on SignPath's hardware — no key files, no
USB token, no yearly fee.

Prepared for you already:

- `.github/workflows/release.yml` — on every `v*` tag it builds
  `CatPP.exe` and `CatPP-Setup.exe` on a GitHub-hosted runner, sends each
  to SignPath for signing (the *signed* `CatPP.exe` is embedded into the
  installer before the installer itself is signed), and publishes a
  GitHub Release with the signed files. Until the variables below exist
  it simply publishes unsigned builds, same as today.
- Version metadata (`VERSIONINFO`: product name *CatPP*, file/product
  version) added to `app.rc` and `installer.rc`. The workflow restamps
  the version from the git tag automatically.
- The installer already has an uninstaller (`/uninstall`), which
  SignPath requires of installers, and it restores previous default apps.

What only you can do (identity/account steps — about 15 minutes total):

## 1. Enable MFA on GitHub

Settings → Password and authentication → enable two-factor authentication.
SignPath requires MFA for every maintainer; no application is reviewed
without it.

## 2. Add the code-signing policy section to your GitHub README

Reviewers look for this. Paste the block below near the end of the
repo README (attribution wording is required verbatim, names linked):

```markdown
## Code signing policy

Free code signing provided by [SignPath.io](https://signpath.io), certificate by [SignPath Foundation](https://signpath.org/).

Maintainer team: **Ardhendu (ARUEXP)** is the sole maintainer and fills all team roles — author of the code, reviewer, and approver of every release.

Privacy: CatPP does not transfer any information to other networked systems unless specifically requested by the user. It is a fully local editor and compiler runner with no telemetry, no accounts and no background network activity.

Releases are built by GitHub Actions from this repository, submitted for signing, manually approved by the maintainer, and published to GitHub Releases.
```

## 3. Make sure the repo contains everything the workflow needs

Committed at repo root: `main.cpp`, `app.rc`, `installer.cpp`,
`installer.rc`, `logo.ico`, the three `.ttf` fonts, `icons/*.svg`,
`svg_res_table.inc`, `busybox64.exe`, and `compiler/mingw.zip`
(85 MB — under GitHub's 100 MB per-file limit). If `mingw.zip` is not
in the repo yet, either commit it or tell me and I'll change the
workflow to download it from a release asset instead.

## 4. Apply at signpath.org/apply

Ready-made answers:

- **Project name:** CatPP
- **Homepage / repository:** https://github.com/ARUEXP/CatPP
- **License:** MIT
- **Downloads:** https://github.com/ARUEXP/CatPP/releases
  (assets: `CatPP.exe`, `CatPP-Setup.exe`)
- **Build system:** GitHub Actions —
  `.github/workflows/release.yml` on GitHub-hosted runners
- **Description:** "CatPP is a lightweight native Win32/GDI+ C/C++ editor
  and instant runner for Windows. The installer bundles unmodified
  third-party open-source payloads (MinGW-w64 compiler and BusyBox,
  both FOSS) so it works offline; signing is requested only for
  CatPP's own binaries, `CatPP.exe` and `CatPP-Setup.exe`. The
  installer registers Start Menu/taskbar/dock entries, Explorer
  context menus and default associations for C/C++/shader files, and
  includes an uninstaller that restores the previous default apps."

## 5. After approval — dashboard + repo settings

In the SignPath dashboard (needs your GitHub login, MFA on):

1. Create the project (slug `catpp`).
2. Create two artifact configurations: `catpp-app` (signs `CatPP.exe`)
   and `catpp-setup` (signs `CatPP-Setup.exe`).
3. Create a signing policy `release-signing` with **manual approval**
   for each request.
4. Install the **SignPath GitHub App** on the repo when prompted
   (used for build-origin verification).
5. Create an API token with submitter permissions.

In the GitHub repo → Settings → Secrets and variables → Actions:

- Secret: `SIGNPATH_API_TOKEN` (from step 5.5)
- Variable: `SIGNPATH_ORGANIZATION_ID` (shown in the dashboard)
- Optional variables if you pick different slugs:
  `SIGNPATH_PROJECT_SLUG`, `SIGNPATH_SIGNING_POLICY_SLUG`,
  `SIGNPATH_APP_CONFIG_SLUG`, `SIGNPATH_SETUP_CONFIG_SLUG`

## 6. Release flow from then on

1. Push a tag like `v1.2.0`.
2. The workflow builds both exes (version stamped from the tag).
3. Two signing requests appear in your SignPath dashboard — **approve
   each one** while the workflow waits for it.
4. Signed `CatPP.exe`, `CatPP-Setup.exe` and `CatPP-Setup.zip` are
   published to the GitHub Release automatically.
5. Sanity-check any signed file in PowerShell:
   `Get-AuthenticodeSignature .\CatPP-Setup.exe` →
   Status **Valid**, signer CN=SignPath Foundation.

Honest notes: the publisher name shown to users will be "SignPath
Foundation" (that's the certificate holder). A brand-new signed binary
can still occasionally trigger the blue SmartScreen reputation screen
until enough downloads build trust — signing removes the
"Unknown Publisher" attachment dialog, which is the one in your
screenshot. If SignPath declines the application, the fallback is a
paid OV certificate (~$150–300/yr from a CA) or Certum's open-source
cloud signing (~€49/yr); the workflow structure stays the same, only
the signing step changes.
