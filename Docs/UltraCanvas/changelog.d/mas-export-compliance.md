- **`package-macos.sh --mas-app`: each store app declares its encryption.**
  `mas_export_compliance_of` holds the declaration: `true` or `false`, and
  later the export compliance code App Store Connect issues. It is written
  into the store bundle's Info.plist as `ITSAppUsesNonExemptEncryption` and
  `ITSEncryptionExportComplianceCode`, so App Store Connect stops asking the
  export questions for every build. `--mas-app` refuses an app without a
  declaration.
