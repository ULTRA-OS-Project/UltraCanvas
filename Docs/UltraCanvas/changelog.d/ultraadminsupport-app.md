- **New target `UltraAdminSupport`** (`BUILD_ULTRAADMINSUPPORT`), the team's application for helping people, and `Apps/UltraAdminShared`, the parts the
  team's applications share. Like the other admin tools it is built by the label `ci:admin` and is never in a public package.
- **UltraFeedback Admin is removed** (`BUILD_ULTRAFEEDBACKADMIN`, `Apps/UltraFeedbackAdmin`): UltraAdminSupport has its pages. Its
  `UltraFeedbackAdmin/settings.json` is to be deleted, because it can hold the feedback service's staff token (`Docs/UltraAdminSupport/README.md`).
