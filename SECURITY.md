# Report a security issue

Report security concerns privately to the repository owner. If **Security >
Report a vulnerability** is available, use it. Otherwise, contact the owner
through the private channel you use to collaborate on Oryn. Don't post
sensitive details in issues, pull requests, or release comments.

Include the Oryn version, Windows version, affected tool, what you expected,
and what happened. Use a synthetic example. Remove account names, file paths,
clipboard contents, signatures, voice recordings, and credentials from logs
or screenshots. Don't attach personal documents.

## Check your installation

Use the [latest Windows release](https://github.com/bong000/Oryn/releases/latest).
The installer is unsigned. Expand **Verify download** in the release notes
and compare its SHA-256 value with the output of this PowerShell command
from the download folder:

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\Oryn-Setup.exe
```

If the values differ, don't run the file. A matching hash checks the download
against the release, not the identity of the publisher.

[Data storage](docs/privacy.md) · [Dependency review](docs/Dependencies.md) · [Native code review](docs/Native-audit.md)
