- **A file uploaded to a drive shows its thumbnail without a download.**
  UltraFiler remembers, for every upload to an FTP, SFTP, WebDAV or cloud
  drive, the local file it came from and its size, and the drive's listing
  draws that file's thumbnail - usually already in the thumbnail cache - for
  as long as the local file is there at the same size. A file whose preview
  was fetched before shows that copy. A rename on the drive keeps the link.
  The record survives a restart (`remote-thumbnails/sources.txt` in the cache
  folder, at most 4096 uploads, the oldest dropped first).
- **A folder can be pasted or dropped onto a drive.** Paste into a drive
  folder used to say it was not a writable folder, and a dropped folder was
  left out. The folder is now made on the drive and its files uploaded into
  it, subfolders included, at most 10000 files per folder; a symbolic link to
  a folder is not followed. When a folder of that name is already there, the
  conflict question offers *Merge* (its files go into the folder on the drive,
  replacing files of the same name) besides *Keep both*; *Replace* for a
  folder merges as well. Merged, each subfolder is looked for on the drive
  when its turn comes and made only when it is not there, so a subfolder the
  drive already has is filled rather than reported as a failure.
- **The upload conflict question is in the reader's language.** The line
  naming the taken name and where it is, what *Keep both* would call the file,
  and the status bar's count of items not uploaded were English in every
  language.
- **A new folder on a drive is ready to be named.** *New folder* on a drive
  goes into rename mode as soon as the drive has made it and the listing
  shows it, as it does on this computer.
- **A failed upload or download asks what to do.** Instead of a line in the
  status bar, a dialog names the file and the folder and offers *Retry*,
  *Skip*, *Skip All* (the rest of this copy reports its failures in the status
  bar only) and *Stop* (the transfers still waiting are dropped, and the
  status bar says how many). A file being fetched to be opened still reports
  as before.
- **Each upload shows in the folder as soon as it is on the drive.** The
  folder display used to ask the server for the whole folder again after
  every file, and the next upload went first, so the display caught up only
  every other file or so - and each of those listings, slow on FTP, held the
  uploads up. A file that went through is now put into the folder's listing
  at once, from the local file's name, size and date, and the server is asked
  for the folder once, after the last upload into it. The display scrolls to
  each new file as it lands, as long as the one before is still on screen:
  scrolled elsewhere, it stays where it was put.
- **Uploads landing no longer interrupt a rename.** Each upload refreshed the
  folder display, which closed a name being typed in it - the new folder made
  on the drive while files went up, say - and lost what was typed. The
  display now waits for the rename to end, then shows what arrived meanwhile.
  The same holds for any other refresh while a name is typed.
