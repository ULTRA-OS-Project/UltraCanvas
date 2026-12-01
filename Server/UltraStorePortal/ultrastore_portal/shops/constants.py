"""The shops, their product kinds and their fixed lists. The keys of the
shops are the advertising areas' (promote/models.py AREAS)."""

SHOPS = [("market", "Marketplace"), ("trade", "B2B trade"), ("video", "Video"), ("music", "Music and podcasts"), ("books", "Books and audiobooks")]
SHOP_NAMES = dict(SHOPS)

# A product's kind (App.kind beyond app, runtime and library) and its shop.
KINDS = [("goods", "Goods"), ("offer", "Trade offer"), ("video", "Video"), ("album", "Album"), ("podcast", "Podcast"),
         ("ebook", "E-book"), ("audiobook", "Audiobook")]
KIND_NAMES = dict(KINDS)
SHOP_OF = {"goods": "market", "offer": "trade", "video": "video", "album": "music", "podcast": "music", "ebook": "books", "audiobook": "books"}
KINDS_OF = {shop: [k for k, s in SHOP_OF.items() if s == shop] for shop, _ in SHOPS}
PRODUCT_KINDS = [k for k, _ in KINDS]
MEDIA_KINDS = ("video", "album", "podcast", "ebook", "audiobook")   # a file is what is sold
TRACK_KINDS = ("album", "podcast")                                  # the file is per track or episode

# What a product's `genre` means in each shop: a department, a category, a
# topic, a genre.
DEPARTMENTS = [("electronics", "Electronics"), ("computers", "Computers"), ("home", "Home and kitchen"), ("garden", "Garden"),
               ("tools", "Tools"), ("fashion", "Fashion"), ("sports", "Sports and outdoors"), ("toys", "Toys"), ("beauty", "Beauty"),
               ("office", "Office"), ("books", "Books and media"), ("other", "Other")]
TRADE_CATEGORIES = [("machinery", "Machinery"), ("electronics", "Electronics and components"), ("materials", "Raw materials"),
                    ("packaging", "Packaging"), ("textiles", "Textiles"), ("chemicals", "Chemicals"), ("food", "Food and agriculture"),
                    ("office", "Office supplies"), ("services", "Services"), ("other", "Other")]
TOPICS = [("tech", "Technology"), ("science", "Science"), ("education", "Education"), ("music", "Music"), ("gaming", "Gaming"),
          ("news", "News"), ("sports", "Sports"), ("travel", "Travel"), ("cooking", "Cooking"), ("art", "Art and design"),
          ("comedy", "Comedy"), ("other", "Other")]
MUSIC_GENRES = [("pop", "Pop"), ("rock", "Rock"), ("electronic", "Electronic"), ("hiphop", "Hip-hop"), ("jazz", "Jazz"),
                ("classical", "Classical"), ("folk", "Folk"), ("metal", "Metal"), ("soundtrack", "Soundtrack"), ("ambient", "Ambient"),
                ("talk", "Talk"), ("other", "Other")]
BOOK_GENRES = [("fiction", "Fiction"), ("crime", "Crime and thriller"), ("scifi", "Science fiction and fantasy"), ("romance", "Romance"),
               ("history", "History"), ("biography", "Biography"), ("science", "Science"), ("business", "Business"), ("children", "Children"),
               ("selfhelp", "Self-help"), ("cooking", "Cooking"), ("other", "Other")]
GENRES_OF = {"market": DEPARTMENTS, "trade": TRADE_CATEGORIES, "video": TOPICS, "music": MUSIC_GENRES, "books": BOOK_GENRES}
GENRE_LABEL = {"market": "Department", "trade": "Category", "video": "Topic", "music": "Genre", "books": "Genre"}
GENRE_NAMES = {shop: dict(genres) for shop, genres in GENRES_OF.items()}
CREATOR_LABEL = {"market": "Brand", "trade": "Manufacturer", "video": "Channel", "music": "Artist", "books": "Author"}

CONDITIONS = [("new", "New"), ("refurbished", "Refurbished"), ("used", "Used")]
CONDITION_NAMES = dict(CONDITIONS)
UNITS = [("piece", "piece"), ("set", "set"), ("kg", "kg"), ("t", "tonne"), ("m", "metre"), ("m2", "square metre"), ("l", "litre"),
         ("box", "box"), ("pallet", "pallet"), ("hour", "hour")]
UNIT_NAMES = dict(UNITS)
LICENCES = [("", "All rights reserved"), ("cc-by", "CC BY"), ("cc-by-sa", "CC BY-SA"), ("cc-by-nc", "CC BY-NC"), ("cc0", "CC0")]
LICENCE_NAMES = dict(LICENCES)
# The advertising placements of each shop's pages (promote/migrations: 0002 and 0004), by what the page is.
PLACEMENTS = {
    "market": {"home": "market-home", "search": "market-search", "category": "market-department", "detail": "market-product"},
    "trade": {"home": "trade-home", "search": "trade-search", "category": "trade-category", "detail": "trade-offer"},
    "video": {"home": "video-grid", "search": "video-search", "category": "video-topic", "detail": "video-next"},
    "music": {"home": "music-home", "search": "music-search", "category": "music-genre", "detail": "music-album"},
    "books": {"home": "books-home", "search": "books-browse", "category": "books-browse", "detail": "books-also"},
}
DELIVERY_STATES = [("preparing", "Preparing"), ("shipped", "Shipped"), ("delivered", "Delivered"), ("returned", "Returned")]
LOW_STOCK = 5
SHORT_SECONDS = 60          # a video of a minute or less is a short
RETURN_DAYS_DEFAULT = 14
