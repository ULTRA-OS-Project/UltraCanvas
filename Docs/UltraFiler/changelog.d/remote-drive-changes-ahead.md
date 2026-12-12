- **A rename on a drive no longer waits for the uploads queued.** Renaming a
  file, deleting one or making a folder on an FTP or cloud drive while a copy
  was going up was carried out only after the last file of the copy, which on
  a slow line could be minutes - and the display went on showing the old
  name until then. Such a change now goes ahead of the uploads and downloads
  waiting and is carried out as soon as the file being sent is in. It still
  waits where it has to: a folder renamed or deleted while files are going
  into it, or a file a download has still to fetch, keeps its place behind
  them, and changes are carried out in the order they were asked for. A
  folder copied onto a drive now has its subfolders made first, then the
  files.
- **FilerFtpServerTest** runs the drive layer against a real FTP server
  (`Tests/ftp_test_server.py`, pyftpdlib): the commands a batch of uploads
  puts on the wire (one listing of the folder after the last, not one per
  file), a folder made only when missing, a refused upload reaching the Retry
  / Skip question, queued uploads dropped, and changes going ahead of the
  queue. It skips unless `ULTRAFILER_FTP_TEST_URL` names a server.
