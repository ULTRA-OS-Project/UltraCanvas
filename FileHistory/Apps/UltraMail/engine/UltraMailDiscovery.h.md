# Apps/UltraMail/engine/UltraMailDiscovery.h

- **0.8.0** the JMAP step: SRV _jmap._tcp and the /.well-known/jmap probe (DiscoverJmap, ParseSrvRecord, BestSrvTarget, LooksLikeJmapServer, JmapServer)
- **0.7.0** IncomingServerUrl: jmap:// for a JMAP incoming server (replaces ImapServerUrl); a protocol change is another mailbox to IncomingMailboxChanged
- **0.6.0** ICloudSetupGuide / OffersICloudSetupGuide: the account wizard's "How to set up an iCloud mail account" info
- **0.5.0** IncomingMailboxChanged: new settings that reach another mailbox
- **0.4.0** ServerNameProblem: a typed server name checked before it is tried
- **0.3.0** settings resolved per account (stored, else presets); a starting point for the manual settings page
