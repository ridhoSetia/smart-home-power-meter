"""
website/backend/recommender_engine.py  --  Penasihat LLM (Tier 3) berbasis Analitik SQLite.

Modul ini membaca analitik historis dari SQLite (energy_analytics.py):
  - perbandingan 24 jam terakhir vs kemarin vs rata-rata 7 hari sebelumnya,
  - pola distribusi 4 blok jam (Time-of-Use) & jam terboros/terhemat,
  - beban dasar/standby (baseload), kejadian hampir trip MCB (>=85%),
  - laju pemakaian & perkiraan tanggal/jam saldo habis.

Jadwal otomatis: pukul 08:00, 14:00, dan 20:00 (slot 02:00 dilewati untuk hemat token),
ditambah pemicu darurat saat DSS berpindah ke WARNING/DANGER (cooldown 5 menit)
dan tombol manual (cooldown 15 detik).

Aturan deterministik (evaluate_dss di main.py) tetap menjadi sumber kebenaran.
"""
import asyncio
import json
import os
import time
import urllib.error
import urllib.request
from collections import deque
from datetime import datetime
from typing import Any, Callable, Deque, Dict, Optional

from energy_analytics import compute_energy_analytics, format_analytics_for_prompt

# Muat file .env otomatis jika ada
_env_path = os.path.join(os.path.dirname(__file__), ".env")
if os.path.exists(_env_path):
    try:
        with open(_env_path, "r", encoding="utf-8") as _f:
            for _line in _f:
                _line = _line.strip()
                if not _line or _line.startswith("#"):
                    continue
                if "=" in _line:
                    _k, _v = _line.split("=", 1)
                    _k, _v = _k.strip(), _v.strip().strip("'\"")
                    if _k and _k not in os.environ:
                        os.environ[_k] = _v
    except Exception:
        pass

LLM_PROVIDER = os.getenv("LLM_PROVIDER", "gemini").strip().lower()
LLM_API_KEY = os.getenv("LLM_API_KEY") or os.getenv("GEMINI_API_KEY", "")
LLM_MODEL = os.getenv("LLM_MODEL", "gemini-3.1-flash-lite")
LLM_BASE_URL = os.getenv("LLM_BASE_URL", "").rstrip("/")

# Slot jadwal otomatis: tiap 6 jam dari 08:00 (skip 02:00 untuk hemat token API)
SCHEDULE_HOURS = (8, 14, 20)
EMERGENCY_COOLDOWN_S = float(os.getenv("LLM_EMERGENCY_COOLDOWN_S", 300))
MANUAL_COOLDOWN_S = 15.0     # jeda minimum untuk tombol manual
ERROR_BACKOFF_S = 120.0      # jeda panggilan otomatis setelah error/limit
HTTP_TIMEOUT_S = 25

REQUIRED_KEYS = (
    "ringkasan_kondisi",
    "temuan_utama",
    "urgensi",
    "tindakan_rekomendasi",
    "dampak_tindakan",
    "saran_token",
)

KEY_ALIASES = {
    "ringkasan_kondisi": ["ringkasan_kondisi", "ringkasan", "kondisi", "summary", "penjelasan", "deskripsi"],
    "temuan_utama": ["temuan_utama", "temuan", "highlight", "insight", "sorotan"],
    "urgensi": ["urgensi", "urgency", "tingkat_urgensi", "level", "status_urgensi"],
    "tindakan_rekomendasi": ["tindakan_rekomendasi", "tindakan", "rekomendasi", "langkah", "actions", "saran"],
    "dampak_tindakan": ["dampak_tindakan", "dampak", "manfaat", "impact", "penghematan", "efek"],
    "saran_token": ["saran_token", "token", "saran_saldo", "saldo", "rekomendasi_token", "info_token"],
}

DEFAULT_ADVICE_VALUES = {
    "ringkasan_kondisi": "Pemakaian daya listrik rumah saat ini dalam batas pemantauan normal.",
    "temuan_utama": "",
    "urgensi": "AMAN",
    "tindakan_rekomendasi": ["Periksa pola jam paling boros di grafik riwayat untuk menjadwalkan ulang beban besar."],
    "dampak_tindakan": "Membantu menjaga beban aman dari batas MCB dan menekan biaya listrik harian.",
    "saran_token": "Pantau estimasi sisa waktu pemakaian listrik.",
}

# Urgensi minimum yang dipaksakan oleh aturan deterministik (LLM tak boleh menurunkan)
URGENCY_FLOOR = {"DANGER": "BAHAYA", "WARNING": "WASPADA"}
URGENCY_RANK = {"AMAN": 0, "WASPADA": 1, "BAHAYA": 2}


def _f(d: Dict[str, Any], key: str) -> float:
    try:
        return float(d.get(key) or 0.0)
    except (TypeError, ValueError):
        return 0.0


class LLMAdvisor:
    def __init__(
        self,
        contract_va: float,
        tarif_per_kwh: float,
        db_path_resolver: Optional[Callable[[], str]] = None,
        max_gap_s: int = 300,
    ):
        self.contract_va = contract_va
        self.tarif = tarif_per_kwh
        self.db_path_resolver = db_path_resolver
        self.max_gap_s = max_gap_s
        self.enabled = bool(LLM_API_KEY) and (LLM_PROVIDER != "openai" or bool(LLM_BASE_URL))
        self._lock = asyncio.Lock()
        self._cache: Optional[Dict[str, Any]] = None
        self._recent_summaries: Deque[str] = deque(maxlen=2)
        self._last_state: Optional[str] = None
        self._last_slot: Optional[str] = None   # format "YYYY-MM-DD HH"
        self._last_call = 0.0                   # time.monotonic()
        self._blocked_until = 0.0

    # ------------------------------------------------------------------
    # API publik
    # ------------------------------------------------------------------
    def snapshot(self) -> Dict[str, Any]:
        """Saran terakhir yang tersimpan (tanpa memanggil LLM)."""
        return {
            "enabled": self.enabled,
            "model": LLM_MODEL if self.enabled else None,
            "schedule": "08:00, 14:00, 20:00",
            "advice": self._cache,
        }

    async def on_telemetry(self, telemetry: Dict[str, Any], dss: Dict[str, Any]) -> None:
        """Dipanggil saat telemetri masuk: hanya memicu pembuatan awal (bila cache kosong)
        atau kondisi darurat saat DSS berubah menjadi WARNING/DANGER."""
        if not self.enabled or self._lock.locked():
            return
        now = time.monotonic()
        if now < self._blocked_until:
            return

        status = dss.get("status")
        is_initial = self._cache is None
        is_emergency_transition = (
            status in ("WARNING", "DANGER")
            and status != self._last_state
            and (now - self._last_call >= EMERGENCY_COOLDOWN_S)
        )
        if is_initial or is_emergency_transition:
            await self._refresh(telemetry, dss, trigger="initial" if is_initial else "emergency")

    async def scheduler_loop(
        self,
        get_latest_telemetry: Callable[[], Dict[str, Any]],
        get_dss: Callable[[Dict[str, Any]], Dict[str, Any]],
        is_device_ready: Callable[[], bool],
    ) -> None:
        """Background loop: menjalankan analisis AI pada pukul 08:00, 14:00, dan 20:00."""
        while True:
            try:
                now_dt = datetime.now()
                slot_key = now_dt.strftime("%Y-%m-%d %H")
                if (
                    self.enabled
                    and now_dt.hour in SCHEDULE_HOURS
                    and now_dt.minute == 0
                    and self._last_slot != slot_key
                    and is_device_ready()
                ):
                    self._last_slot = slot_key
                    telemetry = get_latest_telemetry()
                    dss = get_dss(telemetry)
                    print(f"[LLM] Pemicu analisis otomatis 6-jaman ({slot_key}:00)...")
                    await self._refresh(telemetry, dss, trigger="scheduled_6h")
            except Exception as e:
                print(f"[LLM] Kesalahan scheduler 6-jaman: {e}")
            await asyncio.sleep(30)

    async def advise(self, telemetry: Dict[str, Any], dss: Dict[str, Any]) -> Dict[str, Any]:
        """Permintaan manual (tombol 'Minta Saran AI')."""
        if not self.enabled:
            if self._cache is None:
                self._cache = self._fallback(dss, None, reason="API key LLM belum diatur")
            return self.snapshot()
        idle = not self._lock.locked()
        if idle and time.monotonic() - self._last_call >= MANUAL_COOLDOWN_S:
            await self._refresh(telemetry, dss, trigger="manual")
        return self.snapshot()

    # ------------------------------------------------------------------
    # Internal
    # ------------------------------------------------------------------
    def _load_analytics(self) -> Optional[Dict[str, Any]]:
        if not self.db_path_resolver:
            return None
        try:
            return compute_energy_analytics(
                self.db_path_resolver,
                kontrak_daya_va=self.contract_va,
                tarif_per_kwh=self.tarif,
                max_gap_s=self.max_gap_s,
            )
        except Exception as e:
            print(f"[LLM] Gagal membaca analitik SQLite: {e}")
            return None

    async def _refresh(self, telemetry: Dict[str, Any], dss: Dict[str, Any], trigger: str = "scheduled_6h") -> None:
        async with self._lock:
            now = time.monotonic()
            self._last_call = now
            self._last_state = dss.get("status")

            analytics = await asyncio.to_thread(self._load_analytics)
            try:
                prompt = self._build_prompt(telemetry, dss, analytics)
                text = await asyncio.to_thread(self._call_llm, prompt)
                advice = self._parse(text)
                advice["source"] = "llm"
                advice["error"] = None
            except Exception as e:
                print(f"[LLM] Gagal: {type(e).__name__}: {e}")
                self._blocked_until = now + ERROR_BACKOFF_S
                advice = self._fallback(dss, analytics, reason=str(e))

            advice = self._apply_floor(advice, dss)
            advice["generated_at"] = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
            advice["trigger"] = trigger
            advice["dss_status"] = dss.get("status")
            advice["dss_title"] = dss.get("title")
            if advice.get("source") == "llm" and advice.get("ringkasan_kondisi"):
                self._recent_summaries.append(advice["ringkasan_kondisi"])
            self._cache = advice

    def _build_prompt(
        self,
        t: Dict[str, Any],
        dss: Dict[str, Any],
        analytics: Optional[Dict[str, Any]],
    ) -> str:
        s = _f(t, "apparent_power")
        qs = [_f(t, k) for k in ("q1", "q2", "q3", "q4")]
        now = datetime.now()
        pct = (s / self.contract_va * 100) if self.contract_va > 0 else 0.0
        analytics_text = format_analytics_for_prompt(analytics or {}, self.tarif)

        prev_note = ""
        if self._recent_summaries:
            prev_list = "\n".join(f"  - {item}" for item in self._recent_summaries)
            prev_note = (
                "\nSARAN SEBELUMNYA (jangan mengulang kalimat yang sama; cari sudut pandang/angka baru yang relevan):\n"
                f"{prev_list}\n"
            )

        return f"""Anda adalah analis energi rumah tangga di Indonesia (kontrak {self.contract_va:.0f} VA, listrik prabayar, tarif Rp {self.tarif:.2f}/kWh).
Gunakan Bahasa Indonesia sehari-hari yang santun, lugas, dan mudah dipahami penghuni rumah.
Hindari istilah asing seperti runway atau load shifting; gunakan bahasa Indonesia seperti perkiraan sisa waktu pemakaian atau memindahkan jam pemakaian alat.

DATA REAL-TIME SAAT INI ({now:%d/%m/%Y %H:%M}):
- Tegangan: {_f(t,'voltage'):.1f} V | Arus: {_f(t,'current'):.3f} A | Faktor Daya: {_f(t,'pf'):.1f}%
- Daya Aktif: {_f(t,'power'):.1f} W | Daya Semu: {s:.1f} VA ({pct:.1f}% dari batas {self.contract_va:.0f} VA)
- Saldo Token: {_f(t,'saldo_kwh'):.2f} kWh | Estimasi Bertahan: {_f(t,'runway_hours'):.1f} jam
- Proyeksi TinyML 24 Jam: Q1 (00-06) {qs[0]:.2f} kWh, Q2 (06-12) {qs[1]:.2f} kWh, Q3 (12-18) {qs[2]:.2f} kWh, Q4 (18-24) {qs[3]:.2f} kWh (Total: {sum(qs):.2f} kWh)
- Status Sistem (DSS): {dss.get('status')} ({dss.get('title')}) - {dss.get('message')}

ANALITIK HISTORIS DARI DATABASE SQLITE:
{analytics_text}
{prev_note}
ATURAN WAJIB:
1. "ringkasan_kondisi" WAJIB menyebut minimal 2 angka nyata dari analitik historis (mis. perbandingan kemarin/rata-rata, jam paling boros, beban dasar, atau jumlah kejadian hampir MCB).
2. "temuan_utama" berisi 1 insight paling penting/menarik dari data historis (1 kalimat padat).
3. "tindakan_rekomendasi" berisi 2–3 tindakan spesifik yang mengacu pada jam nyata (mis. jam paling boros vs jam paling hemat). DILARANG menulis saran klise tanpa angka seperti "gunakan alat secara bergantian" atau "pantau saldo secara berkala".
4. "dampak_tindakan" menyebut perkiraan penghematan dalam kWh atau Rupiah/hari berdasarkan data di atas.
5. "saran_token" menyebut perkiraan tanggal/jam saldo habis dan rekomendasi nominal isi ulang token melalui dasbor web JAIRU (jangan menyebut keypad fisik).
6. Jangan mengarang angka pengukuran yang tidak ada di data. Jika baseline kemarin belum cukup data, sampaikan dengan jujur.

Keluarkan output HANYA dalam format JSON valid:
{{
  "ringkasan_kondisi": "2 kalimat ringkas dengan minimal 2 angka perbandingan nyata",
  "temuan_utama": "1 kalimat temuan paling menonjol dari pola historis",
  "urgensi": "AMAN",
  "tindakan_rekomendasi": ["tindakan spesifik 1 dengan acuan jam/angka", "tindakan spesifik 2"],
  "dampak_tindakan": "estimasi dampak penghematan kWh/Rupiah",
  "saran_token": "perkiraan waktu saldo habis & saran isi ulang via dasbor web"
}}"""

    def _call_llm(self, prompt: str) -> str:
        """Panggilan HTTP sinkron (dijalankan di thread agar event loop tidak terblokir)."""
        if LLM_PROVIDER == "openai":
            url = f"{LLM_BASE_URL}/chat/completions"
            sys_prompt = (
                "Anda adalah analis energi listrik rumah tangga di Indonesia. "
                "Anda WAJIB merespons HANYA dalam format JSON valid dengan 6 kunci: "
                "'ringkasan_kondisi', 'temuan_utama', 'urgensi', 'tindakan_rekomendasi', 'dampak_tindakan', dan 'saran_token'."
            )
            body = {
                "model": LLM_MODEL,
                "temperature": 0.35,
                "response_format": {"type": "json_object"},
                "messages": [
                    {"role": "system", "content": sys_prompt},
                    {"role": "user", "content": prompt},
                ],
            }
            headers = {"Authorization": f"Bearer {LLM_API_KEY}"}
        else:
            url = f"https://generativelanguage.googleapis.com/v1beta/models/{LLM_MODEL}:generateContent"
            body = {
                "contents": [{"role": "user", "parts": [{"text": prompt}]}],
                "generationConfig": {"temperature": 0.35, "responseMimeType": "application/json"},
            }
            headers = {"x-goog-api-key": LLM_API_KEY}
        headers["Content-Type"] = "application/json"
        headers["User-Agent"] = "SmartPowerMeter/1.0 (Linux; x86_64)"
        req = urllib.request.Request(
            url, data=json.dumps(body).encode("utf-8"), headers=headers, method="POST"
        )
        try:
            with urllib.request.urlopen(req, timeout=HTTP_TIMEOUT_S) as resp:
                payload = json.loads(resp.read().decode("utf-8"))
        except urllib.error.HTTPError as e:
            detail = e.read().decode("utf-8", "ignore")[:200]
            raise RuntimeError(f"HTTP {e.code} {detail}") from None
        if LLM_PROVIDER == "openai":
            return payload["choices"][0]["message"]["content"]
        parts = payload["candidates"][0]["content"]["parts"]
        return "".join(p.get("text", "") for p in parts)

    @staticmethod
    def _parse(text: str) -> Dict[str, Any]:
        text = text.strip()
        if "```json" in text:
            text = text.split("```json", 1)[1].split("```", 1)[0].strip()
        elif "```" in text:
            text = text.split("```", 1)[1].split("```", 1)[0].strip()

        start, end = text.find("{"), text.rfind("}")
        if start < 0 or end <= start:
            raise ValueError("respons bukan JSON")
        data = json.loads(text[start:end + 1])

        for wrapper in ("rekomendasi", "data", "advisory", "advice", "result"):
            if wrapper in data and isinstance(data[wrapper], dict):
                data = data[wrapper]
                break

        result: Dict[str, Any] = {}
        for canon, aliases in KEY_ALIASES.items():
            val = None
            for a in aliases:
                if a in data and data[a] is not None and str(data[a]).strip():
                    val = data[a]
                    break
            result[canon] = val if val is not None else DEFAULT_ADVICE_VALUES[canon]

        acts = result["tindakan_rekomendasi"]
        if isinstance(acts, list):
            result["tindakan_rekomendasi"] = [str(a).strip() for a in acts if str(a).strip()]
        elif isinstance(acts, str) and acts.strip():
            result["tindakan_rekomendasi"] = [acts.strip()]
        else:
            result["tindakan_rekomendasi"] = DEFAULT_ADVICE_VALUES["tindakan_rekomendasi"]

        if not result["tindakan_rekomendasi"]:
            result["tindakan_rekomendasi"] = DEFAULT_ADVICE_VALUES["tindakan_rekomendasi"]

        urg = str(result["urgensi"]).upper().strip()
        if urg not in URGENCY_RANK:
            urg = "AMAN" if "AMAN" in urg else ("BAHAYA" if "BAHAYA" in urg or "DANGER" in urg else "WASPADA")
        result["urgensi"] = urg

        for k in ("ringkasan_kondisi", "temuan_utama", "dampak_tindakan", "saran_token"):
            result[k] = str(result[k]).strip()

        return result

    def _fallback(self, dss: Dict[str, Any], analytics: Optional[Dict[str, Any]], reason: str) -> Dict[str, Any]:
        """Saran berbasis aturan + analitik lokal bila LLM tidak tersedia."""
        summary = str(dss.get("message", ""))
        highlight = ""
        actions = [
            f"Jaga total beban di bawah {0.75 * self.contract_va:.0f} VA.",
            "Hindari menyalakan beberapa beban besar bersamaan pada jam puncak.",
        ]
        token_msg = "Periksa saldo melalui dasbor web JAIRU."
        if analytics and analytics.get("has_data"):
            summary = (
                f"Pemakaian 24 jam terakhir {analytics['total_kwh']:.2f} kWh "
                f"(~Rp {analytics['estimated_cost_rp']:,}) dengan puncak {analytics['peak_watt']:.0f} W "
                f"pukul {analytics['peak_time']}."
            )
            if analytics.get("vs_yesterday"):
                vy = analytics["vs_yesterday"]
                highlight = f"Konsumsi {vy['trend']} {abs(vy['diff_pct']):.1f}% dibanding kemarin ({vy['diff_kwh']:+.2f} kWh)."
            if analytics.get("peak_hour") and analytics.get("lowest_hour"):
                actions = [
                    f"Pertimbangkan memindahkan beban berat dari jam terboros ({analytics['peak_hour']['label']}) ke jam terhemat ({analytics['lowest_hour']['label']}).",
                    f"Cek perangkat standby karena beban dasar tercatat ~{analytics['baseload_watt']:.0f} W ({analytics['baseload_daily_kwh']:.2f} kWh/hari).",
                ]
            token_msg = f"Perkiraan saldo cukup sampai {analytics['depletion_eta_text']}."

        return {
            "ringkasan_kondisi": summary,
            "temuan_utama": highlight,
            "urgensi": URGENCY_FLOOR.get(dss.get("status"), "AMAN"),
            "tindakan_rekomendasi": actions,
            "dampak_tindakan": "Mencegah MCB trip dan menekan biaya listrik harian.",
            "saran_token": token_msg,
            "source": "rule",
            "error": reason,
        }

    @staticmethod
    def _apply_floor(advice: Dict[str, Any], dss: Dict[str, Any]) -> Dict[str, Any]:
        """Urgensi LLM tidak boleh lebih rendah dari yang ditetapkan aturan deterministik."""
        floor = URGENCY_FLOOR.get(dss.get("status"))
        if floor and URGENCY_RANK[advice["urgensi"]] < URGENCY_RANK[floor]:
            advice["urgensi"] = floor
        return advice
