#!/usr/bin/env bash
# Faz 3: 5 deneyin sıralı çalıştırılması ve performans grafiklerinin üretilmesi.
# NOT: Faz 2 merge sonrası main.c CLI argümanlarına göre kontrol edilecek.
#
# Özelleştirilebilir ortam değişkenleri:
#   APP_BIN=./app
#   TIMEOUT_SEC=75
#   METRICS_CSV=logs/metrics.csv
#   CONFIG_DIR=configs
#   LOG_DIR=logs
#   FIG_DIR=docs/figures

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "$REPO_ROOT"

APP_BIN="${APP_BIN:-./app}"
TIMEOUT_SEC="${TIMEOUT_SEC:-75}"
METRICS_CSV="${METRICS_CSV:-logs/metrics.csv}"
CONFIG_DIR="${CONFIG_DIR:-configs}"
LOG_DIR="${LOG_DIR:-logs}"
FIG_DIR="${FIG_DIR:-docs/figures}"

mkdir -p "$LOG_DIR" "$FIG_DIR"

# 1. Yapılandırma dosyalarının varlığını kontrol et.
missing_configs=()
for i in 1 2 3 4 5; do
    cfg="${CONFIG_DIR}/deney${i}.cfg"
    if [[ ! -f "$cfg" ]]; then
        missing_configs+=("$cfg")
    fi
done

if (( ${#missing_configs[@]} > 0 )); then
    echo "[HATA] Eksik deney yapılandırma dosyası/dosyaları tespit edildi:" >&2
    for cfg in "${missing_configs[@]}"; do
        echo "  - ${cfg}" >&2
    done
    echo "[HATA] Lütfen Faz 2 merge sonrası configs/deney1.cfg..deney5.cfg dosyalarını doğrulayın." >&2
    exit 1
fi

# 2. Uygulama ikili dosyasının çalıştırılabilir olduğunu kontrol et.
if [[ ! -x "$APP_BIN" ]]; then
    echo "[HATA] Uygulama bulunamadı veya çalıştırılabilir değil: ${APP_BIN}" >&2
    echo "[HATA] Önce proje kökünde 'make' komutunu çalıştırın veya APP_BIN ortam değişkenini belirtin." >&2
    exit 1
fi

# 3. 5 deneyi sırayla çalıştır (kilitlenme nedeniyle zaman aşımına uğrayan deneylerde devam et).
echo "=== Faz 3 Deney Çalıştırması Başlıyor ==="
echo "Uygulama: ${APP_BIN} | Zaman aşımı: ${TIMEOUT_SEC}s | Metrik CSV: ${METRICS_CSV}"

for i in 1 2 3 4 5; do
    cfg="${CONFIG_DIR}/deney${i}.cfg"
    log_file="${LOG_DIR}/deney${i}.txt"

    echo ""
    echo "--- Deney ${i}: ${cfg} -> ${log_file} ---"

    set +e
    timeout "${TIMEOUT_SEC}s" "$APP_BIN" "$cfg" 2>&1 | tee "$log_file"
    rc=${PIPESTATUS[0]}
    set -e

    if (( rc == 124 )); then
        echo "[UYARI] Zaman aşımı (${TIMEOUT_SEC}s): Deney ${i} sonlandırıldı; sonraki deneyle devam ediliyor."
    elif (( rc == 0 )); then
        echo "[TAMAM] Deney ${i} başarıyla tamamlandı."
    else
        echo "[UYARI] Deney ${i} sıfır dışı çıkış koduyla bitti (rc=${rc}); sonraki deneyle devam ediliyor."
    fi
done

echo ""
echo "=== Tüm Deneyler Tamamlandı ==="

# 4. Metrik CSV oluştuysa Faz 3 grafiklerini üret.
if [[ -s "$METRICS_CSV" ]]; then
    echo "[BILGI] Metrik CSV bulundu (${METRICS_CSV}), grafikler üretiliyor..."
    python3 scripts/plot_experiments.py --input "$METRICS_CSV" --outdir "$FIG_DIR"
    echo "[TAMAM] Grafikler '${FIG_DIR}' dizinine kaydedildi."
else
    echo "[UYARI] Metrik CSV bulunamadı veya boş (${METRICS_CSV}); grafik üretimi atlandı."
    echo "[UYARI] Faz 2 merge sonrası main.c'nin CSV dışa aktarımını ve METRICS_CSV yolunu kontrol edin."
fi
