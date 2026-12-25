- **Several devices: each device connects directly.** A direct connection
  is now between two devices, not two people: a linked device has its own
  with each device of the person you chat with, and a message goes straight
  to every device of theirs that is online instead of through the relay.
  Until now only main devices connected directly, and everything for or
  from a linked device went through the relay. Setting a connection up is
  the device's own doing - signed with its key and naming the device it is
  for - so no other device, and no relay, can open one in its name. A
  device that is switched off is not asked for a connection with every
  message. Calls are still made between main devices, and your own devices
  do not connect to each other directly yet.
- **Several devices: at home, on the local network.** A linked device now
  takes part on the local network like your main one - each device proves
  itself with its own key and your ID's certificate for it - so it finds
  the people near you, and they find it, with no relay. Your own devices
  find each other there too and connect directly: what you write or do on
  one is on the other without passing the relay. A device you have removed
  is not let in, although it can still show its certificate. The form that
  links a device has the box *Also find people on this network* for it.
