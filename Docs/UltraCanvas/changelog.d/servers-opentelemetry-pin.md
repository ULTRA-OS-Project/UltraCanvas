- **Every FastAPI service holds opentelemetry-api below 1.46**, as the
  ChatCube relay does: UltraFeedback, UltraStorePay, UltraStoreMarket,
  OAuthCallback and UltraAIModelServer. With FastAPI 0.165 and
  opentelemetry-api 1.46.0 every request answered 500 (`TypeError` from
  `get_logger` in FastAPI's telemetry), failing their tests on a fresh
  install. Their `pyproject.toml` (and `requirements.txt` where there is
  one) carry the pin until a FastAPI release follows the new signature.
