import html
import re
from datetime import datetime

import altair as alt
import pandas as pd
import streamlit as st

st.set_page_config(page_title="IoT Command Center", page_icon="📡", layout="wide")

# ====== Link Google Sheets ======
DEFAULT_URL = ""

C_NO, C_TEMP, C_HUM, C_TIME, C_SOIL, C_STATUS = (
    "No", "temp", "hum", "timestemp", "soil", "pump"
)

SENSORS = {
    C_TEMP: dict(name="Suhu Lingkungan", unit="°C", lo=0, hi=60, fmt="{:.1f}", color="#f97316"),
    C_HUM: dict(name="Kelembapan Udara", unit="%", lo=0, hi=100, fmt="{:.1f}", color="#06b6d4"),
    C_SOIL: dict(name="Kelembapan Tanah", unit="ADC", lo=0, hi=1024, fmt="{:.0f}", color="#10b981"),
}

CSS = """
<style>
/* Tema Gelap Control Center */
.stApp {
    background-color: #0b1120;
    color: #e2e8f0;
}
[data-testid="stHeader"] {
    background-color: rgba(11, 17, 32, 0.8);
}

/* Header Atas */
.topbar {
    display: flex;
    justify-content: space-between;
    align-items: center;
    padding: 1.2rem 1.6rem;
    border-radius: 14px;
    background: linear-gradient(90deg, #1e293b 0%, #0f172a 100%);
    border: 1px solid #334155;
    margin-bottom: 1.2rem;
}
.topbar-title {
    font-size: 1.5rem;
    font-weight: 800;
    color: #38bdf8;
    letter-spacing: 0.03em;
}
.topbar-sub {
    font-size: 0.85rem;
    color: #94a3b8;
}
.pulse-dot {
    display: inline-block;
    width: 10px;
    height: 10px;
    border-radius: 50%;
    background: #10b981;
    box-shadow: 0 0 10px #10b981;
    margin-right: 8px;
    animation: blink 1.4s infinite;
}
@keyframes blink { 0%, 100% { opacity: 1; } 50% { opacity: 0.3; } }

/* Kartu Gauge Melingkar */
.gauge-card {
    background: #1e293b;
    border: 1px solid #334155;
    border-radius: 16px;
    padding: 1.2rem;
    text-align: center;
    box-shadow: 0 4px 20px rgba(0, 0, 0, 0.25);
}
.gauge-label {
    font-size: 0.85rem;
    font-weight: 700;
    text-transform: uppercase;
    letter-spacing: 0.06em;
    color: #94a3b8;
    margin-bottom: 0.6rem;
}
.gauge-sub {
    font-size: 0.8rem;
    color: #cbd5e1;
    margin-top: 0.5rem;
}

/* Kartu Status Pompa */
.pump-box {
    background: #1e293b;
    border: 1px solid #334155;
    border-radius: 16px;
    padding: 1.2rem;
    height: 100%;
    display: flex;
    flex-direction: column;
    justify-content: center;
    align-items: center;
    text-align: center;
}
.pump-pill {
    padding: 0.45rem 1.4rem;
    border-radius: 8px;
    font-size: 1.3rem;
    font-weight: 800;
    letter-spacing: 0.05em;
    margin: 0.7rem 0;
}
</style>
"""


def to_csv_url(url: str):
    m = re.search(r"/d/([a-zA-Z0-9-_]+)", url)
    if not m:
        return None
    gid = re.search(r"gid=(\d+)", url)
    return (
        f"https://docs.google.com/spreadsheets/d/{m.group(1)}/export"
        f"?format=csv&gid={gid.group(1) if gid else 0}"
    )


@st.cache_data(ttl=5)
def load_data(csv_url: str) -> pd.DataFrame:
    df = pd.read_csv(csv_url)
    df.columns = df.columns.str.strip()
    for c in SENSORS:
        if c in df:
            df[c] = pd.to_numeric(df[c], errors="coerce")
    if C_TIME in df:
        df[C_TIME] = pd.to_datetime(df[C_TIME], errors="coerce", dayfirst=True)
    return df.dropna(how="all")


def status_style(s) -> tuple[str, str]:
    t = str(s).lower()
    if any(k in t for k in ("on", "nyala", "aktif", "panas", "hot", "tinggi", "bahaya")):
        return "#ef4444", "rgba(239, 68, 68, 0.15)"
    if any(k in t for k in ("off", "mati", "standby", "normal", "aman", "ok", "ideal")):
        return "#10b981", "rgba(16, 185, 129, 0.15)"
    return "#38bdf8", "rgba(56, 189, 248, 0.15)"


def radial_gauge_card(cfg, value, prev) -> str:
    pct = max(0.0, min(100.0, (value - cfg["lo"]) / (cfg["hi"] - cfg["lo"]) * 100))
    radius = 46
    circumference = 2 * 3.14159 * radius
    offset = circumference - (pct / 100.0) * circumference

    d = value - prev
    diff_str = f"+{cfg['fmt'].format(d)}" if d > 0 else cfg["fmt"].format(d)
    val_str = cfg["fmt"].format(value)

    return f"""
    <div class="gauge-card">
        <div class="gauge-label">{cfg['name']}</div>
        <svg width="120" height="120" viewBox="0 0 120 120">
            <circle cx="60" cy="60" r="{radius}" fill="none" stroke="#334155" stroke-width="10" />
            <circle cx="60" cy="60" r="{radius}" fill="none" stroke="{cfg['color']}" stroke-width="10"
                    stroke-dasharray="{circumference:.1f}" stroke-dashoffset="{offset:.1f}"
                    stroke-linecap="round" transform="rotate(-90 60 60)" />
            <text x="60" y="58" text-anchor="middle" fill="#f8fafc" font-size="20" font-weight="800">{val_str}</text>
            <text x="60" y="76" text-anchor="middle" fill="#94a3b8" font-size="11" font-weight="600">{cfg['unit']}</text>
        </svg>
        <div class="gauge-sub">Perubahan: <b>{diff_str} {cfg['unit']}</b></div>
    </div>
    """


def pump_status_card(text, stamp) -> str:
    fg, bg = status_style(text)
    return f"""
    <div class="pump-box">
        <div class="gauge-label">Status Aktuator / Pompa</div>
        <div class="pump-pill" style="color:{fg}; background:{bg}; border:1px solid {fg};">
            {html.escape(str(text)).upper()}
        </div>
        <div class="gauge-sub">Update: {html.escape(stamp)}</div>
    </div>
    """


def multi_line_chart(df, x, xtype, selected_keys):
    melted = df.melt(
        id_vars=[x],
        value_vars=selected_keys,
        var_name="Sensor",
        value_name="Nilai",
    )
    melted["Label"] = melted["Sensor"].map(lambda k: SENSORS[k]["name"])
    domain = [SENSORS[k]["name"] for k in selected_keys]
    range_colors = [SENSORS[k]["color"] for k in selected_keys]

    chart = (
        alt.Chart(melted)
        .mark_line(strokeWidth=2.5, point=alt.OverlayMarkDef(size=35))
        .encode(
            x=alt.X(field=x, type=xtype, title="Waktu" if xtype == "temporal" else "Urutan"),
            y=alt.Y("Nilai:Q", title="Pembacaan Sensor", scale=alt.Scale(zero=False)),
            color=alt.Color(
                "Label:N",
                scale=alt.Scale(domain=domain, range=range_colors),
                legend=alt.Legend(title=None, orient="top"),
            ),
            tooltip=[
                alt.Tooltip(field=x, type=xtype, title="Waktu"),
                alt.Tooltip("Label:N", title="Sensor"),
                alt.Tooltip("Nilai:Q", title="Nilai", format=".1f"),
            ],
        )
        .properties(height=300)
        .configure(background="#1e293b")
        .configure_axis(gridColor="#334155", labelColor="#cbd5e1", titleColor="#cbd5e1")
        .configure_legend(labelColor="#f8fafc")
        .interactive()
    )
    return chart


def render_dashboard(csv_url, last_n, temp_limit):
    try:
        df = load_data(csv_url)
    except Exception as e:
        st.error(f"Gagal terhubung ke Google Sheets: {e}")
        return

    missing = [c for c in SENSORS if c not in df]
    if missing:
        st.warning(f"Kolom wajib tidak ditemukan: {missing}. Terbaca: {list(df.columns)}")
        return

    df = df.dropna(subset=list(SENSORS)).tail(last_n).reset_index(drop=True)
    if df.empty:
        st.warning("Data valid masih kosong.")
        return

    if C_TIME in df and df[C_TIME].notna().any():
        x, xtype = C_TIME, "temporal"
    else:
        if C_NO not in df:
            df[C_NO] = range(1, len(df) + 1)
        x, xtype = C_NO, "quantitative"

    last = df.iloc[-1]
    prev = df.iloc[-2] if len(df) > 1 else last
    stamp = last[x].strftime("%d %b %Y • %H:%M:%S") if xtype == "temporal" else f"Data #{last[x]}"

    if last[C_TEMP] > temp_limit:
        st.error(f"🚨 PERINGATAN SUHU TINGGI: {last[C_TEMP]:.1f} °C (Batas: {temp_limit:.1f} °C)")

    # Baris 1: 4 Kartu Gauge & Status Pompa
    cols = st.columns(4)
    for col, (key, cfg) in zip(cols, SENSORS.items()):
        col.markdown(
            radial_gauge_card(cfg, float(last[key]), float(prev[key])),
            unsafe_allow_html=True,
        )
    if C_STATUS in df:
        cols[3].markdown(pump_status_card(last[C_STATUS], stamp), unsafe_allow_html=True)

    st.markdown("<br>", unsafe_allow_html=True)

    # Baris 2: Grafik Utama (Kiri) + Ringkasan Statistik & Distribusi (Kanan)
    left, right = st.columns([2, 1])

    with left:
        st.markdown("#### 📈 Tren Sensor Real-Time")
        pilih = st.multiselect(
            "Filter Parameter",
            list(SENSORS),
            default=[C_TEMP, C_HUM],
            format_func=lambda c: SENSORS[c]["name"],
            label_visibility="collapsed",
        )
        if pilih:
            st.altair_chart(multi_line_chart(df, x, xtype, pilih), use_container_width=True)

        # Grafik Khusus Tanah (skala 0-1024 terpisah agar tidak merusak skala suhu/kelembapan)
        st.markdown("#### 🌱 Grafik Kelembapan Tanah (ADC)")
        soil_chart = (
            alt.Chart(df)
            .mark_bar(color="#10b981", cornerRadiusTopLeft=3, cornerRadiusTopRight=3)
            .encode(
                x=alt.X(field=x, type=xtype, title=None),
                y=alt.Y(field=C_SOIL, type="quantitative", title="Nilai ADC"),
                tooltip=[alt.Tooltip(field=x, type=xtype), alt.Tooltip(field=C_SOIL, type="quantitative")],
            )
            .properties(height=180)
            .configure(background="#1e293b")
            .configure_axis(gridColor="#334155", labelColor="#cbd5e1", titleColor="#cbd5e1")
            .interactive()
        )
        st.altair_chart(soil_chart, use_container_width=True)

    with right:
        st.markdown("#### 📊 Ringkasan Min / Max")
        stat = df[list(SENSORS)].agg(["min", "mean", "max"]).T.round(1)
        stat.index = [SENSORS[k]["name"] for k in stat.index]
        stat.columns = ["Min", "Rata2", "Max"]
        st.dataframe(stat, use_container_width=True)

        if C_STATUS in df and df[C_STATUS].notna().any():
            st.markdown("#### ⚙️ Aktivitas Pompa")
            cnt = df[C_STATUS].value_counts().reset_index()
            cnt.columns = ["Status", "Total"]
            bar = (
                alt.Chart(cnt)
                .mark_bar(cornerRadius=6)
                .encode(
                    x=alt.X("Total:Q", title="Jumlah Log"),
                    y=alt.Y("Status:N", title=None),
                    color=alt.Color("Status:N", scale=alt.Scale(range=["#10b981", "#ef4444", "#38bdf8"]), legend=None),
                )
                .properties(height=140)
                .configure(background="#1e293b")
                .configure_axis(gridColor="#334155", labelColor="#cbd5e1", titleColor="#cbd5e1")
            )
            st.altair_chart(bar, use_container_width=True)

        st.download_button(
            "📥 Ekspor Log CSV",
            df.to_csv(index=False).encode("utf-8"),
            "log_iot_project2.csv",
            "text/csv",
            use_container_width=True,
        )

    # Baris 3: Log Tabel di bagian bawah dalam Expander
    with st.expander("📋 Lihat Log Data Lengkap", expanded=False):
        st.dataframe(df.iloc[::-1], hide_index=True, use_container_width=True)


# ---------------- Top Header & Kontrol Horizontal (Tanpa Sidebar) ----------------
st.markdown(CSS, unsafe_allow_html=True)
st.markdown(
    f"""
    <div class="topbar">
        <div>
            <div class="topbar-title"><span class="pulse-dot"></span>IOT TELEMETRY HUB</div>
            <div class="topbar-sub">Sistem Pemantauan Mikroklimat & Irigasi Otomatis</div>
        </div>
        <div class="topbar-sub">Sinkronisasi: <b>{datetime.now():%H:%M:%S}</b></div>
    </div>
    """,
    unsafe_allow_html=True,
)

# Panel Konfigurasi Cepat (Expander di atas)
with st.expander("⚙️ Konfigurasi Sumber Data & Interval", expanded=False):
    c1, c2, c3, c4 = st.columns([3, 1, 1, 1])
    sheet_url = c1.text_input("URL Google Sheets", value=DEFAULT_URL)
    live = c2.toggle("Live Stream", value=True)
    refresh = c3.number_input("Refresh (dtk)", 5, 120, 10, disabled=not live)
    last_n = c4.number_input("Limit Baris", 20, 1000, 100, step=10)
    temp_limit = st.slider("Threshold Alarm Suhu (°C)", 20.0, 50.0, 35.0, 0.5)

csv_url = to_csv_url(sheet_url)
if not csv_url:
    st.error("URL Google Sheets tidak valid.")
    st.stop()


@st.fragment(run_every=refresh if live else None)
def main_fragment():
    render_dashboard(csv_url, last_n, temp_limit)


main_fragment()