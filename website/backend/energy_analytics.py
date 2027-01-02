"""
website/backend/energy_analytics.py -- Modul Analitik Energi Historis (Shared).

Mengolah data telemetry_history di SQLite menjadi metrik terstruktur yang
bermakna (tanpa mengirim ribuan baris mentah ke LLM) untuk dipakai bersama oleh:
  1. LLMAdvisor (Saran AI otomatis tiap 6 jam & manual)
  2. WhatsAppAlertEngine (Ringkasan Energi Harian WA)

Tanpa dependensi eksternal (hanya pustaka standar Python).
"""

import sqlite3
from collections import defaultdict
from datetime import datetime, timedelta
from typing import Any, Callable, Dict, List, Optional, Tuple


BLOCK_LABELS: List[Tuple[str, str, int, int]] = [
    ("dini_hari", "00:00–06:00", 0, 6),
    ("pagi", "06:00–12:00", 6, 12),
    ("siang", "12:00–18:00", 12, 18),
    ("malam", "18:00–24:00", 18, 24),
]

DAY_NAMES_ID = ["Senin", "Selasa", "Rabu", "Kamis", "Jumat", "Sabtu", "Minggu"]
MONTH_NAMES_ID = ["", "Jan", "Feb", "Mar", "Apr", "Mei", "Jun", "Jul", "Agu", "Sep", "Okt", "Nov", "Des"]


def _parse_ts(ts: Any) -> Optional[datetime]:
    if not ts:
        return None
    s = str(ts).strip()
    for fmt in ("%Y-%m-%d %H:%M:%S", "%Y-%m-%dT%H:%M:%S"):
        try:
            return datetime.strptime(s[:19], fmt)
        except ValueError:
            continue
    return None


def _integrate_series(
    rows: List[Dict[str, Any]],
    max_gap_s: int = 300,
) -> Dict[str, Any]:
    """Hitung kWh (trapesium), puncak daya, PF rata-rata, jam terboros, dan blok waktu."""
    total_ws = 0.0
    by_hour_ws: Dict[int, float] = defaultdict(float)
    by_block_ws: Dict[str, float] = defaultdict(float)
    by_day_ws: Dict[str, float] = defaultdict(float)

    prev_t: Optional[datetime] = None
    prev_p = 0.0

    for r in rows:
        t = r["_dt"]
        p = float(r.get("power") or 0.0)
        if prev_t is not None:
            dt = (t - prev_t).total_seconds()
            if 0 < dt <= max_gap_s:
                ws = (prev_p + p) / 2.0 * dt
                total_ws += ws
                by_hour_ws[prev_t.hour] += ws
                by_day_ws[prev_t.strftime("%Y-%m-%d")] += ws
                for key, _, h_start, h_end in BLOCK_LABELS:
                    if h_start <= prev_t.hour < h_end:
                        by_block_ws[key] += ws
                        break
        prev_t, prev_p = t, p

    total_kwh = total_ws / 3_600_000.0
    return {
        "total_kwh": total_kwh,
        "by_hour_kwh": {h: ws / 3_600_000.0 for h, ws in by_hour_ws.items()},
        "by_block_kwh": {k: ws / 3_600_000.0 for k, ws in by_block_ws.items()},
        "by_day_kwh": {d: ws / 3_600_000.0 for d, ws in by_day_ws.items()},
    }


def _count_overload_events(
    rows: List[Dict[str, Any]],
    threshold_va: float,
    min_gap_s: int = 120,
) -> Tuple[int, List[str]]:
    """Hitung berapa kali beban menyentuh > 90% kontrak (dikelompokkan agar tidak ganda)."""
    if threshold_va <= 0:
        return 0, []
    limit_va = 0.90 * threshold_va
    events: List[str] = []
    last_event_dt: Optional[datetime] = None
    in_event = False

    for r in rows:
        t = r["_dt"]
        s_va = float(r.get("apparent_power") or 0.0)
        if s_va > limit_va:
            if not in_event and (last_event_dt is None or (t - last_event_dt).total_seconds() >= min_gap_s):
                events.append(t.strftime("%H:%M"))
                last_event_dt = t
                in_event = True
        elif s_va < 0.75 * threshold_va:
            in_event = False

    return len(events), events


def _compute_baseload_watt(rows: List[Dict[str, Any]]) -> float:
    """Estimasi beban dasar/standby (persentil ke-10 dari sampel saat daya > 1 W,
    diutamakan jendela dini hari 01:00–04:00 bila cukup sampel)."""
    night_p = sorted(
        float(r.get("power") or 0.0)
        for r in rows
        if 1 <= r["_dt"].hour <= 4 and float(r.get("power") or 0.0) > 1.0
    )
    sample = night_p if len(night_p) >= 10 else sorted(
        float(r.get("power") or 0.0)
        for r in rows
        if float(r.get("power") or 0.0) > 1.0
    )
    if not sample:
        return 0.0
    idx = max(0, min(len(sample) - 1, int(len(sample) * 0.10)))
    return round(sample[idx], 1)


def _format_eta(hours: float, now: datetime) -> str:
    if hours <= 0 or hours > 900:
        return "Belum dapat diperkirakan"
    eta = now + timedelta(hours=hours)
    day_name = DAY_NAMES_ID[eta.weekday()]
    mon_name = MONTH_NAMES_ID[eta.month]
    return f"{day_name}, {eta.day:02d} {mon_name} ~{eta:%H:%M}"


def _delta_info(current: float, baseline: Optional[float]) -> Optional[Dict[str, Any]]:
    if baseline is None or baseline <= 0.01:
        return None
    diff = current - baseline
    pct = (diff / baseline) * 100.0
    return {
        "baseline_kwh": round(baseline, 3),
        "diff_kwh": round(diff, 3),
        "diff_pct": round(pct, 1),
        "trend": "naik" if pct > 3 else ("turun" if pct < -3 else "stabil"),
    }


def _fetch_rows(conn: sqlite3.Connection, start: datetime, end: datetime) -> List[Dict[str, Any]]:
    raw = conn.execute(
        """
        SELECT timestamp, voltage, current, power, apparent_power, pf,
               saldo_kwh, runway_hours, q1, q2, q3, q4
        FROM telemetry_history
        WHERE timestamp BETWEEN ? AND ?
        ORDER BY timestamp ASC
        """,
        (start.strftime("%Y-%m-%d %H:%M:%S"), end.strftime("%Y-%m-%d %H:%M:%S")),
    ).fetchall()
    out: List[Dict[str, Any]] = []
    for r in raw:
        d = dict(r)
        dt = _parse_ts(d.get("timestamp"))
        if dt is not None:
            d["_dt"] = dt
            out.append(d)
    return out


def compute_energy_analytics(
    db_path_resolver: Callable[[], str],
    kontrak_daya_va: float = 1300.0,
    tarif_per_kwh: float = 1444.70,
    max_gap_s: int = 300,
    now: Optional[datetime] = None,
) -> Dict[str, Any]:
    """Bangun ringkasan analitik energi 24 jam + perbandingan 7 hari dari SQLite."""
    ref_now = now or datetime.now()
    start_24h = ref_now - timedelta(hours=24)
    start_48h = ref_now - timedelta(hours=48)
    start_8d = ref_now - timedelta(days=8)

    conn = sqlite3.connect(db_path_resolver(), timeout=10)
    conn.row_factory = sqlite3.Row
    try:
        rows_24h = _fetch_rows(conn, start_24h, ref_now)
        rows_prev_24h = _fetch_rows(conn, start_48h, start_24h)
        rows_8d = _fetch_rows(conn, start_8d, ref_now)
    finally:
        conn.close()

    if not rows_24h:
        return {
            "has_data": False,
            "generated_at": ref_now.strftime("%Y-%m-%d %H:%M:%S"),
            "sample_count_24h": 0,
            "days_available": 0,
            "total_kwh": 0.0,
            "estimated_cost_rp": 0,
            "peak_watt": 0.0,
            "peak_va": 0.0,
            "peak_time": "-",
            "avg_pf": 0.0,
            "low_pf_time": "-",
            "baseload_watt": 0.0,
            "baseload_daily_kwh": 0.0,
            "end_saldo_kwh": 0.0,
            "runway_hours": 0.0,
            "burn_rate_kwh_per_day": 0.0,
            "depletion_eta_text": "Belum dapat diperkirakan",
            "tinyml_q": [0.0, 0.0, 0.0, 0.0],
            "blocks": [],
            "peak_block": None,
            "lowest_block": None,
            "peak_hour": None,
            "lowest_hour": None,
            "overload_count": 0,
            "overload_times": [],
            "vs_yesterday": None,
            "vs_avg_7d": None,
        }

    int_24h = _integrate_series(rows_24h, max_gap_s=max_gap_s)
    total_kwh = round(int_24h["total_kwh"], 3)
    estimated_cost_rp = int(round(total_kwh * tarif_per_kwh))

    # Puncak daya + waktu
    peak_row = max(rows_24h, key=lambda r: float(r.get("power") or 0.0))
    peak_watt = round(float(peak_row.get("power") or 0.0), 1)
    peak_va_row = max(rows_24h, key=lambda r: float(r.get("apparent_power") or 0.0))
    peak_va = round(float(peak_va_row.get("apparent_power") or 0.0), 1)
    peak_time = peak_row["_dt"].strftime("%H:%M")

    # PF rata-rata (hanya saat ada beban > 0.5 VA) & jam PF terendah
    active_pf_rows = [
        r for r in rows_24h
        if float(r.get("apparent_power") or 0.0) > 0.5 and r.get("pf") is not None and float(r["pf"]) > 0
    ]
    if active_pf_rows:
        avg_pf = round(sum(float(r["pf"]) for r in active_pf_rows) / len(active_pf_rows), 1)
        low_pf_row = min(active_pf_rows, key=lambda r: float(r["pf"]))
        low_pf_time = low_pf_row["_dt"].strftime("%H:%M")
        low_pf_val = round(float(low_pf_row["pf"]), 1)
    else:
        avg_pf = 0.0
        low_pf_time = "-"
        low_pf_val = 0.0

    # Beban dasar / standby
    baseload_watt = _compute_baseload_watt(rows_24h)
    baseload_daily_kwh = round((baseload_watt * 24.0) / 1000.0, 2)

    # Blok waktu (Time-of-Use)
    blocks: List[Dict[str, Any]] = []
    for key, label, _, _ in BLOCK_LABELS:
        kwh = round(int_24h["by_block_kwh"].get(key, 0.0), 3)
        pct = round((kwh / total_kwh * 100.0), 1) if total_kwh > 0 else 0.0
        blocks.append({"key": key, "label": label, "kwh": kwh, "pct": pct})
    active_blocks = [b for b in blocks if b["kwh"] > 0]
    peak_block = max(active_blocks, key=lambda b: b["kwh"]) if active_blocks else None
    lowest_block = min(active_blocks, key=lambda b: b["kwh"]) if active_blocks else None

    # Jam paling boros & paling hemat
    active_hours = [(h, kwh) for h, kwh in int_24h["by_hour_kwh"].items() if kwh > 0]
    peak_hour = None
    lowest_hour = None
    if active_hours:
        ph, pk = max(active_hours, key=lambda x: x[1])
        lh, lk = min(active_hours, key=lambda x: x[1])
        peak_hour = {"label": f"{ph:02d}:00–{(ph + 1) % 24:02d}:00", "kwh": round(pk, 3), "avg_watt": round(pk * 1000.0, 0)}
        lowest_hour = {"label": f"{lh:02d}:00–{(lh + 1) % 24:02d}:00", "kwh": round(lk, 3), "avg_watt": round(lk * 1000.0, 0)}

    # Kejadian hampir trip MCB (> 90%)
    overload_count, overload_times = _count_overload_events(rows_24h, kontrak_daya_va)

    # Perbandingan dengan 24 jam sebelumnya (kemarin)
    prev_kwh: Optional[float] = None
    if len(rows_prev_24h) >= 5:
        prev_kwh = _integrate_series(rows_prev_24h, max_gap_s=max_gap_s)["total_kwh"]
    vs_yesterday = _delta_info(total_kwh, prev_kwh)

    # Perbandingan dengan rata-rata hari-hari sebelumnya (hingga 7 hari ke belakang)
    int_8d = _integrate_series(rows_8d, max_gap_s=max_gap_s)
    today_key = ref_now.strftime("%Y-%m-%d")
    prior_days = [kwh for day, kwh in int_8d["by_day_kwh"].items() if day != today_key and kwh > 0.01]
    prior_days_7 = prior_days[-7:]
    avg_7d_kwh = (sum(prior_days_7) / len(prior_days_7)) if prior_days_7 else None
    vs_avg_7d = _delta_info(total_kwh, avg_7d_kwh)

    # Saldo, laju bakar & estimasi waktu habis
    last_row = rows_24h[-1]
    end_saldo = round(float(last_row.get("saldo_kwh") or 0.0), 2)
    q_vals = [
        round(float(last_row.get("q1") or 0.0), 3),
        round(float(last_row.get("q2") or 0.0), 3),
        round(float(last_row.get("q3") or 0.0), 3),
        round(float(last_row.get("q4") or 0.0), 3),
    ]
    recent_rates = prior_days[-3:] + ([total_kwh] if total_kwh > 0.05 else [])
    burn_rate = round(sum(recent_rates) / len(recent_rates), 2) if recent_rates else 0.0
    if burn_rate > 0.05 and end_saldo > 0:
        est_hours = (end_saldo / burn_rate) * 24.0
    else:
        est_hours = float(last_row.get("runway_hours") or 0.0)
    depletion_eta_text = _format_eta(est_hours, ref_now) if end_saldo > 0 else "Saldo habis"

    return {
        "has_data": True,
        "generated_at": ref_now.strftime("%Y-%m-%d %H:%M:%S"),
        "sample_count_24h": len(rows_24h),
        "days_available": len(prior_days) + 1,
        "total_kwh": total_kwh,
        "estimated_cost_rp": estimated_cost_rp,
        "peak_watt": peak_watt,
        "peak_va": peak_va,
        "peak_time": peak_time,
        "avg_pf": avg_pf,
        "low_pf_val": low_pf_val,
        "low_pf_time": low_pf_time,
        "baseload_watt": baseload_watt,
        "baseload_daily_kwh": baseload_daily_kwh,
        "end_saldo_kwh": end_saldo,
        "runway_hours": round(est_hours, 1),
        "burn_rate_kwh_per_day": burn_rate,
        "depletion_eta_text": depletion_eta_text,
        "tinyml_q": q_vals,
        "blocks": blocks,
        "peak_block": peak_block,
        "lowest_block": lowest_block,
        "peak_hour": peak_hour,
        "lowest_hour": lowest_hour,
        "overload_count": overload_count,
        "overload_times": overload_times[:5],
        "vs_yesterday": vs_yesterday,
        "vs_avg_7d": vs_avg_7d,
    }


def format_analytics_for_prompt(a: Dict[str, Any], tarif_per_kwh: float = 1444.70) -> str:
    """Ringkas hasil analitik menjadi konteks teks padat untuk prompt LLM."""
    if not a.get("has_data"):
        return "Data historis SQLite belum tersedia."

    lines = [
        f"- Total pemakaian 24 jam terakhir: {a['total_kwh']:.2f} kWh (~Rp {a['estimated_cost_rp']:,})",
        f"- Jumlah hari data historis tersedia: {a['days_available']} hari",
    ]

    if a.get("vs_yesterday"):
        vy = a["vs_yesterday"]
        cost_diff = int(round(vy["diff_kwh"] * tarif_per_kwh))
        lines.append(
            f"- Dibanding 24 jam sebelumnya (kemarin): {vy['trend'].upper()} "
            f"{vy['diff_kwh']:+.2f} kWh ({vy['diff_pct']:+.1f}%, ~Rp {cost_diff:+,}) dari {vy['baseline_kwh']:.2f} kWh"
        )
    else:
        lines.append("- Dibanding kemarin: baseline kemarin belum cukup data (jujur sampaikan ke pengguna)")

    if a.get("vs_avg_7d"):
        v7 = a["vs_avg_7d"]
        lines.append(
            f"- Dibanding rata-rata hari sebelumnya: {v7['trend'].upper()} "
            f"{v7['diff_kwh']:+.2f} kWh ({v7['diff_pct']:+.1f}%) dari rata-rata {v7['baseline_kwh']:.2f} kWh/hari"
        )

    lines.append(f"- Beban puncak 24 jam: {a['peak_watt']:.0f} W ({a['peak_va']:.0f} VA) pada pukul {a['peak_time']}")
    lines.append(
        f"- Beban dasar/standby (persentil 10): {a['baseload_watt']:.0f} W (~{a['baseload_daily_kwh']:.2f} kWh/hari)"
    )

    if a.get("overload_count", 0) > 0:
        times_str = ", ".join(a["overload_times"])
        lines.append(f"- Kejadian beban kritis MCB (>90%): {a['overload_count']} kali (pukul {times_str})")
    else:
        lines.append("- Kejadian beban kritis MCB (>90%): 0 kali (aman)")

    lines.append(f"- Rata-rata Faktor Daya (PF): {a['avg_pf']:.1f}% (terendah {a['low_pf_val']:.1f}% pukul {a['low_pf_time']})")

    if a.get("blocks"):
        block_str = ", ".join(f"{b['label']}: {b['kwh']:.2f} kWh ({b['pct']:.0f}%)" for b in a["blocks"])
        lines.append(f"- Distribusi blok waktu: {block_str}")
    if a.get("peak_hour"):
        lines.append(f"- Jam paling boros: {a['peak_hour']['label']} ({a['peak_hour']['kwh']:.2f} kWh, ~{a['peak_hour']['avg_watt']:.0f} W)")
    if a.get("lowest_hour"):
        lines.append(f"- Jam paling hemat: {a['lowest_hour']['label']} ({a['lowest_hour']['kwh']:.2f} kWh, ~{a['lowest_hour']['avg_watt']:.0f} W)")

    lines.append(
        f"- Laju pemakaian rata-rata: {a['burn_rate_kwh_per_day']:.2f} kWh/hari "
        f"| Perkiraan saldo habis: {a['depletion_eta_text']} (±{a['runway_hours']:.1f} jam)"
    )
    return "\n".join(lines)
