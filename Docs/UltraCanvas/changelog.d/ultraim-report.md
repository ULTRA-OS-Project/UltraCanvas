- **UltraIM: reporting to the moderators (plugin ABI 17).** `UltraIM_Report`
  sends a chat, or messages in it, to the network's moderators, in the steps
  the network asks for (`UltraIMReportState`: a reason, some words, the
  messages). `UltraIMProviderInfo::reporting` says where it works. Telegram
  implements it with `reportChat`.
