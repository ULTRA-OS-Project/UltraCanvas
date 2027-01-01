# UltraCanvas/include/HTMLReader/HTMLPageLoader.h

- **1.4.0** (2026-10-22) PageLoaderServices::fetchResource: a subresource fetched with the page it is for (a browser's cookie rules); media addresses checked with AllowsResource
- **1.3.0** downloads: LoadedPage keeps an Other answer's bytes and the name to save it as (DownloadFileName); Content-Disposition: attachment is a download; a non-page over the size limit is a truncated download, not an error
- **1.2.0** LoadPost and PageLoaderServices::post: the page a form's POST answers with
- **1.1.0** @import: the sheets a linked sheet or a <style> imports are fetched before the page is ready too (up to 4 deep, within maxStyleSheets), and RewriteCssUrls makes their addresses absolute
- **1.0.0**
