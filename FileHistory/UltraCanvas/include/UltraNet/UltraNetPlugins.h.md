# UltraCanvas/include/UltraNet/UltraNetPlugins.h

- **0.5.4** host ABI 4: UltraNet_ResolveProxy / UltraNet_DescribeProxy, so a plug-in's own libcurl handles follow the proxy setting, and UltraNet_TcpOpen / UltraNet_SocketDetach for one that is not libcurl's
- **0.5.3** UltraNetMailMessage::rawMessage: a message sent exactly as it is
- **0.5.2** ISshTunnelPlugin; UltraNetRemoteOptions moved to UltraNetSsh.h, with the host key
- **0.5.1** IServiceDiscoveryPlugin (mDNS / DNS-SD advertising)
- **0.5.0** IMailboxProtocolPlugin::WatchMailbox / StopWatching (push); host ABI 3: SSE streaming, request cancel, the mail-message builder
- **0.4.2** IMailboxProtocolPlugin::CreateFolder / DeleteFolder
- **0.4.1** IMailboxProtocolPlugin::ExpungeMessage
- **0.4.0** (Stage 3)
