- **UltraIM: reports and the end of an account on ChatCube Direct.** Plug-in
  modules have to be rebuilt (ABI 28).
  - `UltraIM_DeleteAccount` deletes an account at its service and on this device
    (`UltraIMProviderInfo::accountDeletion`);
    `UltraIMDeviceSafety::isDeletedAtService` says that it was deleted elsewhere.
  - `UltraIM_AcceptTerms` keeps which version of the service's terms the owner
    accepted; `UltraIMAccountProfile::acceptedTerms` is the last one.
  - `UltraIM_Report` works for ChatCube Direct too, with relay 1.18.0.
