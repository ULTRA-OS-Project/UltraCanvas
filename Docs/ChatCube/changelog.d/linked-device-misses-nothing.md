- **Fixed:** a message written in the moment somebody linked a new device
  could miss that device for good - whoever wrote it had not heard of the
  device yet, and nobody sent it there later. The new device now gets such a
  message, file, change or deletion all the same, from others and from its
  owner's other devices. What was sent before it was linked still does not
  reach it. Works with the relay as it is.
- **Fixed:** a message that was waiting for a main device which its owner
  replaced meanwhile could stay undelivered; it now goes to the new one.
- **Fixed:** deleting a chat now also removes the copies of your messages
  that ChatCube keeps until the other side has confirmed them.
