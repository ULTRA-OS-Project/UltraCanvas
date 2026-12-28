- **Fixed:** a message written in the moment a logged-out device was let back
  in could miss that device for good - whoever wrote it had not heard yet
  that the device was back, and made no copy for it. ChatCube now keeps such
  a copy and asks the relay: a device that is back gets the message, or the
  file, all the same. What is written while a device really is logged out
  still does not reach it, then or later. Works with the relay as it is.
