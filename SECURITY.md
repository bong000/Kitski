# Report a security issue

Use **Security > Report a vulnerability** on GitHub to send a private report.
If that option is unavailable, contact the repository owner privately.

Include your Oryn and Windows versions, the affected tool, steps to reproduce
the issue, and the expected and actual results. Use sample files and remove
personal information and credentials from logs and screenshots.

## Check your installation

Use the [latest Windows release](https://github.com/bong000/Oryn/releases/latest).
The installer is unsigned. Expand **Verify download** in the release notes
and compare its SHA-256 value with the output of this PowerShell command
from the download folder:

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\Oryn-Setup.exe
```

If the hashes differ, discard the download.

[Data storage](docs/privacy.md) · [Dependency review](docs/Dependencies.md) · [Native code review](docs/Native-audit.md)
