from pathlib import Path


root = Path(__file__).resolve().parents[1]
sdkconfig = (root / "sdkconfig").read_text(encoding="utf-8")
defaults = (root / "sdkconfig.defaults").read_text(encoding="utf-8")

assert "CONFIG_ESP_HOSTED_SDIO_OPTIMIZATION_RX_NONE=y" in sdkconfig
assert "CONFIG_ESP_HOSTED_SDIO_OPTIMIZATION_RX_STREAMING_MODE is not set" in sdkconfig
assert "CONFIG_ESP_HOSTED_SDIO_OPTIMIZATION_RX_NONE=y" in defaults

print("PASS: ESP-Hosted SDIO uses fixed packet RX instead of streaming realloc")
