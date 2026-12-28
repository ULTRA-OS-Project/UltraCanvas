- **Fixed: a computer that was told to use *Recover my ChatCube ID* had no
  such button.** When your ChatCube ID is on two computers and the other one
  is its main device, this one cannot sign in: it showed your chats, sent
  nothing, and named a button that only the first page of a computer without
  an ID has. The notice over the chats now has two:
  - *Link this device* - both computers work, each with a key of its own;
  - *Recover my ChatCube ID* - this computer becomes the main device, by the
    link that is e-mailed to your ID's confirmed address; the other one is
    told that it is none any more, and can be linked again. Recovery need not
    have been turned on for it: this computer still has your ID's key (your
    relay has to be 1.17.0 or later). If your ID had another main device
    before, it works once none of your devices was connected for seven days.
  - Either way your chats, your password and what you wrote meanwhile stay
    on this computer; the messages that waited go out once it is connected.
- *Settings > Networks > Devices* on such a computer says the same, where it
  used to show the computer as the main device.
- A relay that has a trouble of its own while a computer signs in is no
  longer reported as "your main device is another computer".
