#!/usr/bin/env bash
# Faz 5: Teslim öncesi salt okunur denetim betiği (ZIP oluşturmaz, dosya silmez).
# NOT: Faz 2 merge sonrası main.c CLI argümanlarına göre kontrol edilecek.

set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
REPO_ROOT="$(cd "${SCRIPT_DIR}/.." && pwd)"
cd "$REPO_ROOT"

ok_count=0
warn_count=0
missing_count=0

mark_ok() {
    echo "[OK]    $*"
    ok_count=$((ok_count + 1))
}

mark_warn() {
    echo "[UYARI] $*"
    warn_count=$((warn_count + 1))
}

mark_missing() {
    echo "[EKSIK] $*"
    missing_count=$((missing_count + 1))
}

echo "============================================================"
echo "  Teslim Öncesi Denetim Raporu (Salt Okunur)"
echo "============================================================"

# 1. Git katkı ve commit kontrolü
echo ""
echo "--- 1. Git Katkı ve Commit Kontrolü ---"
if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    echo "Commit dağılımı (git shortlog -sn --all):"
    git shortlog -sn --all | sed 's/^/  /'

    all_authors="$(git log --all --format='%an <%ae>' 2>/dev/null || true)"

    check_member() {
        local display_name="$1"
        local pattern="$2"
        local count
        count="$(printf '%s\n' "$all_authors" | grep -Eic "$pattern" || true)"
        if (( count > 0 )); then
            mark_ok "Üye katkısı mevcut: ${display_name} (${count} commit)"
        else
            mark_missing "Üye katkısı bulunamadı: ${display_name}"
        fi
    }

    check_member "Getra1338 (Burak Erdağ)" "Getra1338|burak\.?erdag"
    check_member "gonulturhan-cyber (Zeynep Gönül Turhan)" "gonulturhan|zeynep.*turhan|turhan"
    check_member "zehrasancakl (Zehra Sancaklı)" "zehrasancakl|zehra.*sancakl|sancakl"
else
    mark_warn "Geçerli bir git deposu tespit edilemedi."
fi

# 2. Teknik rapor (docs/REPORT.pdf) denetimi
echo ""
echo "--- 2. Teknik Rapor (docs/REPORT.pdf) Denetimi ---"
report_pdf="docs/REPORT.pdf"
if [[ ! -f "$report_pdf" ]]; then
    mark_missing "${report_pdf} henüz oluşturulmamış (üretmek için: typst compile docs/report.typ docs/REPORT.pdf)."
else
    mark_ok "${report_pdf} mevcut."
    if command -v pdfinfo >/dev/null 2>&1; then
        pages="$(pdfinfo "$report_pdf" 2>/dev/null | awk '/^Pages:/ {print $2}')"
        if [[ -n "$pages" ]]; then
            if (( pages >= 6 && pages <= 10 )); then
                mark_ok "Sayfa sayısı şartname aralığında: ${pages} sayfa (hedef: 6–10)."
            else
                mark_warn "Sayfa sayısı hedef aralığın dışında: ${pages} sayfa (hedef: 6–10)."
            fi
        else
            mark_warn "pdfinfo çıktısından sayfa sayısı okunamadı."
        fi
    else
        mark_warn "pdfinfo kurulu değil; sayfa sayısı denetimi atlandı."
    fi

    if command -v pdftotext >/dev/null 2>&1; then
        pdf_text="$(pdftotext "$report_pdf" - 2>/dev/null || true)"
        code_hits="$(printf '%s\n' "$pdf_text" | grep -nE '`|\#include\b|\bpthread_mutex_t\b|;[[:space:]]*$' || true)"
        if [[ -z "$code_hits" ]]; then
            mark_ok "PDF metninde backtick, #include, pthread_mutex_t veya ';' ile biten satır bulunmadı."
        else
            hit_count="$(printf '%s\n' "$code_hits" | wc -l)"
            mark_warn "PDF metninde olası kod izi (${hit_count} satır):"
            printf '%s\n' "$code_hits" | head -n 10 | sed 's/^/    /'
        fi
    else
        mark_warn "pdftotext kurulu değil; PDF kod-yasağı denetimi atlandı."
    fi
fi

# 3. Zorunlu dosya varlığı özeti
echo ""
echo "--- 3. Zorunlu Dosya Varlığı Özeti ---"
for f in Makefile README.md src/common/utils.c src/common/utils.h; do
    if [[ -f "$f" ]]; then
        mark_ok "Dosya mevcut: ${f}"
    else
        mark_missing "Dosya eksik: ${f}"
    fi
done

src_c_files=(src/*.c)
src_h_files=(src/*.h)
if [[ -f "${src_c_files[0]}" ]]; then
    mark_ok "src/*.c bulundu (${#src_c_files[@]} dosya): ${src_c_files[*]}"
else
    mark_missing "src/ altında .c dosyası bulunamadı."
fi

if [[ -f "${src_h_files[0]}" ]]; then
    mark_ok "src/*.h bulundu (${#src_h_files[@]} dosya): ${src_h_files[*]}"
else
    mark_missing "src/ altında .h dosyası bulunamadı."
fi

missing_cfgs=()
for i in 1 2 3 4 5; do
    if [[ ! -f "configs/deney${i}.cfg" ]]; then
        missing_cfgs+=("configs/deney${i}.cfg")
    fi
done
if (( ${#missing_cfgs[@]} == 0 )); then
    mark_ok "configs/deney1.cfg..deney5.cfg (5/5) mevcut."
else
    mark_missing "Eksik config dosyaları (${#missing_cfgs[@]}/5): ${missing_cfgs[*]}"
fi

missing_logs=()
for i in 1 2 3 4 5; do
    if [[ ! -f "logs/deney${i}.txt" ]]; then
        missing_logs+=("logs/deney${i}.txt")
    fi
done
if (( ${#missing_logs[@]} == 0 )); then
    mark_ok "logs/deney1.txt..deney5.txt (5/5) mevcut."
else
    mark_missing "Eksik log dosyaları (${#missing_logs[@]}/5): ${missing_logs[*]}"
fi

# 4. sem_t kullanım kontrolü (ikili dosyalar hariç)
echo ""
echo "--- 4. sem_t Kullanım Kontrolü ---"
sem_hits="$(grep -rnI "sem_t" src/ 2>/dev/null || true)"
if [[ -z "$sem_hits" ]]; then
    mark_ok "src/ (src/common/ dahil) içinde sem_t eşleşmesi yok (0 eşleşme)."
else
    sem_count="$(printf '%s\n' "$sem_hits" | wc -l)"
    mark_warn "src/ (src/common/ dahil) içinde sem_t eşleşmesi bulundu (${sem_count} satır):"
    printf '%s\n' "$sem_hits" | sed 's/^/    /'
fi

echo ""
echo "============================================================"
echo "  Özet: ${ok_count} OK | ${warn_count} UYARI | ${missing_count} EKSIK"
echo "============================================================"
exit 0
