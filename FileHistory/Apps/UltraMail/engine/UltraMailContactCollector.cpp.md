# Apps/UltraMail/engine/UltraMailContactCollector.cpp

- **0.6.0** incoming mail never adds a no-reply address; CollectedNoReply
- **0.5.0** a service only with its domain proven; NeverWrittenTo
- **0.4.0** incoming mail adds only known services, and never a blocked or forgotten address; Collect reads "Name <address>"
- **0.3.0** CollectSenders: a batch in one read and one transaction
- **0.2.0** known services are collected as business contacts
