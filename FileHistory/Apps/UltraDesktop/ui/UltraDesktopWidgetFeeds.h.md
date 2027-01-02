# Apps/UltraDesktop/ui/UltraDesktopWidgetFeeds.h

- **0.14.0** EarthView::Service::JmaMap, a map that comes in tiles (EarthTileUrl)
- **0.13.0** the daily rates of the European Central Bank and of other central banks (OfficialRates, FetchEcbRates, FetchBankRates); StockQuote::day, closesDoubtful
- **0.12.0** Europe and Africa as a globe; a news feed's website and its logo (NewsSiteHost, FetchNewsLogo)
- **0.11.0** a round Earth in space (EarthView::globe) is a whole picture on any screen (EarthWallpaperFit)
- **0.10.0** the Earth over Europe alone and over India and the Middle East (EarthView::srs, landscape, product); a picture in another size (EarthFormat, WallpaperEarthFormat)
- **0.9.0** EarthView::Service: pictures from EUMETSAT and JMA too, and only by daylight where one is dark at night (EarthServiceName, EarthServiceCredit)
- **0.8.0** the CO2 level of every year since 1880 (Co2History, Co2Report::years)
- **0.7.0** commodities (Commodities, CommodityName, CommodityUnitWords), pictures of the Earth (EarthViews, FetchEarthPicture) and the CO2 level (ParseCo2, FetchCo2)
- **0.6.1** ParseStockChart: a day over whose close is not given yet counts with its price; a future's change is the one against its settlement
- **0.6.0** stock indexes: StockIndexes, FindStockIndex; StockQuote::closeDays, MonthPercent; a day Yahoo lists twice (its close so far, then the live price) counts once
- **0.5.0** ULTRA OS News: a post's cover (NewsItem::image), fetched for the pinned ones
- **0.4.0** ULTRA OS News (kUltraNewsUrl, ParseUltraNews, FetchUltraNews); NewsItem::category, categoryName, pinned
- **0.3.0** air quality (AirQualityUrl, ParseAirQuality, FetchAirQuality) and its bands
- **0.2.0** share prices from Finnhub too (FinnhubQuoteUrl, ParseFinnhubQuote, StockSourceOptions), each source the other's fallback; StockQuote::source
- **0.1.0**
