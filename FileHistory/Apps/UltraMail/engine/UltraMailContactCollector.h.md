# Apps/UltraMail/engine/UltraMailContactCollector.h

- **0.6.0** never a no-reply address from incoming mail; CollectedNoReply
- **0.5.0** a service only with its domain proven (SenderSeen, verifiedDomain); NeverWrittenTo
- **0.4.0** incoming mail adds only known services, never a blocked or forgotten address; the rules above; Collect reads "Name <address>"
- **0.3.0** CollectSenders: a batch of senders (a sync's new mail) in one read of the address book and one transaction
- **0.2.0** CollectSender files a known service under Services with the service's name as the organization
