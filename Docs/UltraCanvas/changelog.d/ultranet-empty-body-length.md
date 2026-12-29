- **UltraNet names the length of a request without a body.** A PUT, POST or
  PATCH with nothing in it went out without a `Content-Length`, which servers
  such as Amazon S3 and Cloudflare R2 refuse (411). It says
  `Content-Length: 0` now - synchronous, asynchronous and in a session -
  unless the request names a length of its own.
