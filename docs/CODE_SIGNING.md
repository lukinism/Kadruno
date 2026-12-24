# Code signing policy

**[0.8.0](https://github.com/lukinism/Kadruno/releases/tag/v0.8.0)** · Статус подписи Windows указан в описании выпуска. Приложения macOS имеют локальную подпись ad hoc без Developer ID и нотариализации Apple. See release notes for Windows signing status. Both Mac apps are ad hoc signed without Developer ID or notarization.

## Roles and controls

- Committer, reviewer of external contributions and release approver — [lukinism](https://github.com/lukinism).
- Contributors submit pull requests. The maintainer reviews external changes before inclusion. Accounts with repository or signing access must use multi-factor authentication.
- Release tags must identify reviewed commits on main. The product name is Kadruno and the product version must match the release tag. Only Kadruno.exe is eligible for signing. Qt, Microsoft runtime files, yt-dlp and FFmpeg are excluded from signing requests.
- When enabled, GitHub Actions submits the executable built from the tag after tests pass. The approver checks the source, build provenance, tag and version in SignPath before approving each request. Failed, rejected or invalid signatures stop publication. The release ZIP is assembled after signature verification.
- Each release lists the ZIP SHA-256 digest. The digest checks file integrity and does not authenticate the publisher.

**Attribution to use only after approval and activation** — “Free code signing provided by [SignPath.io](https://signpath.io/), certificate by [SignPath Foundation](https://signpath.org/).” This statement does not apply to unsigned releases.

[Privacy policy](PRIVACY.md) · [Release workflow](../.github/workflows/windows.yml) · [Настройка SignPath](RELEASING.md)
