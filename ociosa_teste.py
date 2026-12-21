import re
import sys
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.lines import Line2D
from matplotlib.patches import Patch
from scipy.stats import wilcoxon

ALPHA = 0.05
COL_INSTANCIA = "instancia"
COLS_HEURISTICAS = ["LS", "RI", "ENAR", "MinMax"]

# Nomes esperados nos CSVs (ajuste aqui caso o CSV use outro cabeçalho)
COL_RKO = "average RKO"
COL_DP = "average DP"
COL_TIME = "media_best_time"


def limpar_numericas(df: pd.DataFrame, colunas: list[str]) -> pd.DataFrame:
    for col in colunas:
        if col not in df.columns:
            continue
        if not pd.api.types.is_numeric_dtype(df[col]):
            s = (
                df[col]
                .astype(str)
                .str.strip()
                .str.replace(",", ".", regex=False)
                .replace({
                    "": np.nan, "-": np.nan, "nan": np.nan, "NaN": np.nan,
                    "None": np.nan, "inf": np.nan, "-inf": np.nan,
                    "TL": np.nan, "N/A": np.nan, "NA": np.nan,
                })
            )
            df[col] = pd.to_numeric(s, errors="coerce")
        df[col] = df[col].replace([np.inf, -np.inf], np.nan)
    return df


def carregar_csv(caminho: str) -> pd.DataFrame:
    df = pd.read_csv(caminho, sep=None, engine="python", encoding="utf-8-sig")
    df.columns = [str(c).strip() for c in df.columns]
    df[COL_INSTANCIA] = df[COL_INSTANCIA].astype(str).str.strip()
    cols_num = COLS_HEURISTICAS + [COL_RKO, COL_DP, COL_TIME, "N_max", "N_min", "N"]
    return limpar_numericas(df, cols_num)


def classificar_conjunto(nome: str) -> str:
    mapa = [
        ("03s-10b", "#A"), ("06s-25b", "#B"), ("15s-50b", "#C"),
        ("25s-100b", "#D"), ("50s-200b", "#E"), ("100s-500b", "#F"),
    ]
    for chave, rotulo in mapa:
        if chave in str(nome):
            return rotulo
    return "Outro"


def classificar_tipo(nome: str) -> str:
    m = re.search(r"-(\d+)b-(\d+)b-", str(nome))
    if not m:
        return "Outro"
    return "Total" if int(m.group(1)) == int(m.group(2)) else "Parcial"


def extrair_indice_final(nome: str) -> int:
    m = re.search(r"-(\d+)$", str(nome))
    return int(m.group(1)) if m else 0


def rodar_wilcoxon(vals_nmax: np.ndarray, vals_nmin: np.ndarray) -> tuple[float, float, int, int, int]:
    """Compara N_max vs. N_min (minimização: diff > 0 indica vantagem de N_min)."""
    diff = vals_nmax - vals_nmin
    v = int(np.sum(diff > 1e-12))
    d = int(np.sum(diff < -1e-12))
    e = len(diff) - v - d
    nz = diff[np.abs(diff) > 1e-12]
    if len(nz) == 0:
        return 0.0, 1.0, v, e, d
    metodo = "exact" if len(nz) <= 25 else "approx"
    try:
        res = wilcoxon(nz, alternative="two-sided", method=metodo)
    except TypeError:
        res = wilcoxon(nz, alternative="two-sided", mode=metodo)
    return float(res.statistic), float(res.pvalue), v, e, d


def fmt_p_pt(p: float) -> str:
    if p < 0.001:
        return "p < 0,001"
    return f"p = {p:.4f}".replace(".", ",")


def preparar_tabela(df_nmax: pd.DataFrame, df_nmin: pd.DataFrame) -> pd.DataFrame:
    # Determina N_max e N_min (usa colunas explícitas se existirem; senão calcula das 4 heurísticas)
    if "N_max" not in df_nmax.columns:
        if "N" in df_nmax.columns:
            df_nmax["N_max"] = df_nmax["N"]
        else:
            df_nmax["N_max"] = df_nmax[COLS_HEURISTICAS].max(axis=1, skipna=True)

    if "N_min" in df_nmin.columns:
        df_nmin_N = df_nmin[[COL_INSTANCIA, "N_min"]]
    elif "N" in df_nmin.columns:
        df_nmin_N = df_nmin[[COL_INSTANCIA, "N"]].rename(columns={"N": "N_min"})
    else:
        df_nmax["N_min"] = df_nmax[COLS_HEURISTICAS].min(axis=1, skipna=True)
        df_nmin_N = None

    cols_base = [COL_INSTANCIA, "N_max", COL_RKO, COL_DP, COL_TIME]
    if df_nmin_N is None:
        cols_base.append("N_min")

    df = pd.merge(
        df_nmax[cols_base],
        df_nmin[[COL_INSTANCIA, COL_RKO, COL_DP, COL_TIME]],
        on=COL_INSTANCIA,
        suffixes=("_max", "_min"),
        how="inner",
    )
    if df_nmin_N is not None:
        df = pd.merge(df, df_nmin_N, on=COL_INSTANCIA, how="left")

    if df.empty:
        raise ValueError("Nenhuma instância em comum encontrada entre os dois CSVs.")

    df["conjunto"] = df[COL_INSTANCIA].apply(classificar_conjunto)
    df["tipo"] = df[COL_INSTANCIA].apply(classificar_tipo)
    df["subconjunto"] = df["conjunto"] + " (" + df["tipo"] + ")"

    # Ordena de #D (Parcial) até #F (Total), preservando a ordem -1, -2
    ordem_conj = {"#A": 1, "#B": 2, "#C": 3, "#D": 4, "#E": 5, "#F": 6, "Outro": 9}
    ordem_tipo = {"Parcial": 0, "Total": 1, "Outro": 2}
    df["_o1"] = df["conjunto"].map(ordem_conj)
    df["_o2"] = df["tipo"].map(ordem_tipo)
    df["_o3"] = df[COL_INSTANCIA].apply(extrair_indice_final)
    df = (
        df.sort_values(["_o1", "_o2", "_o3", COL_INSTANCIA])
        .drop(columns=["_o1", "_o2", "_o3"])
        .reset_index(drop=True)
    )

    # Percentual de chaves ociosas
    df["idle_max_%"] = (df["N_max"] - df[f"{COL_RKO}_max"]) / df["N_max"] * 100.0
    df["idle_min_%"] = (df["N_min"] - df[f"{COL_RKO}_min"]) / df["N_min"] * 100.0

    # Variação relativa (%): negativo = N_min menor (melhor)
    df["var_time_%"] = np.where(
        df[f"{COL_TIME}_max"] > 0,
        (df[f"{COL_TIME}_min"] - df[f"{COL_TIME}_max"]) / df[f"{COL_TIME}_max"] * 100.0,
        0.0,
    )
    df["gap_rko_%"] = (df[f"{COL_RKO}_min"] - df[f"{COL_RKO}_max"]) / df[f"{COL_RKO}_max"] * 100.0

    return df


def imprimir_relatorio(df: pd.DataFrame) -> dict:
    print("\n" + "=" * 120)
    print(f"COMPARAÇÃO N_max (PADRÃO) vs. N_min (MÍNIMO DAS HEURÍSTICAS) | n = {len(df)} instâncias")
    print("=" * 120)

    cols_view = [
        "subconjunto", COL_INSTANCIA, "N_max", "N_min", "idle_max_%", "idle_min_%",
        f"{COL_TIME}_max", f"{COL_TIME}_min", "var_time_%",
        f"{COL_RKO}_max", f"{COL_RKO}_min", "gap_rko_%",
        f"{COL_DP}_max", f"{COL_DP}_min",
    ]
    print(df[cols_view].to_string(index=False, float_format=lambda x: f"{x:6.2f}"))

    print("\n" + "-" * 120)
    print("RESUMO POR CENÁRIO (PARCIAL vs. TOTAL)")
    print("-" * 120)
    for tipo, g in df.groupby("tipo"):
        print(
            f"{tipo:8s} (n={len(g):2d}) | Ociosidade: {g['idle_max_%'].mean():5.1f}% -> {g['idle_min_%'].mean():4.1f}% | "
            f"Tempo: {g[f'{COL_TIME}_max'].mean():6.2f}s -> {g[f'{COL_TIME}_min'].mean():6.2f}s "
            f"(Var. média {g['var_time_%'].mean():+6.2f}%) | "
            f"RKO: {g[f'{COL_RKO}_max'].mean():6.2f} -> {g[f'{COL_RKO}_min'].mean():6.2f} "
            f"(Gap médio {g['gap_rko_%'].mean():+5.2f}%)"
        )

    print("\n" + "-" * 120)
    print(f"TESTE PAREADO BILATERAL DE WILCOXON (alpha = {ALPHA}; V = N_min menor / melhor)")
    print("-" * 120)

    metricas = [
        ("media_best_time (s)", f"{COL_TIME}_max", f"{COL_TIME}_min", "var_time_%", "Var. média"),
        ("average RKO",         f"{COL_RKO}_max",  f"{COL_RKO}_min",  "gap_rko_%",  "Gap médio"),
        ("average DP",          f"{COL_DP}_max",   f"{COL_DP}_min",   None,         None),
        ("Chaves ociosas (%)",  "idle_max_%",      "idle_min_%",      None,         None),
    ]

    resultados = {}
    for nome, cmax, cmin, cvar, rot_var in metricas:
        w, p, v, e, d = rodar_wilcoxon(df[cmax].values, df[cmin].values)
        m_max = df[cmax].mean()
        m_min = df[cmin].mean()
        var_txt = f" | {rot_var}: {df[cvar].mean():+6.2f}%" if cvar else ""
        sig = "SIGNIFICATIVO" if p < ALPHA else "sem dif. sig."
        print(
            f"{nome:20s} | N_max={m_max:6.2f} | N_min={m_min:6.2f}{var_txt:23s} | "
            f"V/E/D={v:2d}/{e:2d}/{d:2d} | W={w:5.1f} | p={p:.4f} ({sig})"
        )
        resultados[nome] = {"W": w, "p": p, "V": v, "E": e, "D": d, "m_max": m_max, "m_min": m_min}

    return resultados


def gerar_figura(df: pd.DataFrame, res: dict, prefixo_saida: str = "fig_comparacao_nmin_nmax"):
    plt.rcParams.update({"font.family": "DejaVu Sans"})
    fig, (ax1, ax2, ax3) = plt.subplots(
        1, 3, figsize=(13.2, 6.0), sharey=True,
        gridspec_kw={"width_ratios": [1.10, 1.18, 1.06], "wspace": 0.14},
    )

    y = np.arange(len(df))

    # --- Painel (a): % de chaves ociosas (Dumbbell) ---
    ri = res["Chaves ociosas (%)"]
    for i, r in df.iterrows():
        ax1.plot([r["idle_min_%"], r["idle_max_%"]], [i, i], color="#9AA5B1", linewidth=1.8, zorder=2)
    ax1.scatter(df["idle_max_%"], y, color="#D95F02", s=52, zorder=3)
    ax1.scatter(df["idle_min_%"], y, color="#1B5E9E", s=52, zorder=4)
    ax1.axvline(0, color="#627D98", linewidth=0.8, linestyle="--", zorder=1)

    m_id_max = f"{df['idle_max_%'].mean():.1f}%".replace(".", ",")
    m_id_min = f"{df['idle_min_%'].mean():.1f}%".replace(".", ",")
    ax1.set_title(
        f"(a) Chaves ociosas (%)\nWilcoxon: {fmt_p_pt(ri['p'])} | V/E/D: {ri['V']}/{ri['E']}/{ri['D']}",
        fontsize=9.2, fontweight="bold", color="#102A43", pad=10,
    )
    #ax1.set_xlabel("Chaves ociosas (%)", fontsize=8.6, color="#1F2933")
    ax1.set_xlim(min(-3.0, float(df["idle_min_%"].min()) - 2.5), max(40.0, float(df["idle_max_%"].max()) + 5.0))
    ax1.grid(axis="x", linestyle=":", color="#D9E2EC", zorder=0)

    # --- Painel (b): Variação no tempo até a melhor solução (%) ---
    rt = res["media_best_time (s)"]
    vals_t = df["var_time_%"].values
    max_abs_t = float(np.max(np.abs(vals_t))) if len(vals_t) else 10.0
    cap_t = 120.0 if max_abs_t > 160.0 else max(25.0, float(np.ceil(max_abs_t / 10.0) * 10.0))
    plot_t = np.clip(vals_t, -cap_t, cap_t)
    lim_t = cap_t * 1.32

    cores_t = ["#1B5E9E" if v < -1e-9 else ("#C0392B" if v > 1e-9 else "#9AA5B1") for v in vals_t]
    ax2.barh(y, plot_t, height=0.58, color=cores_t, alpha=0.90, zorder=3)
    ax2.axvline(0, color="#243B53", linewidth=1.0, zorder=2)
    ax2.set_xlim(-lim_t, lim_t)

    for i, (v_real, v_plot) in enumerate(zip(vals_t, plot_t)):
        if abs(v_real) < 1e-9:
            ax2.plot(0, i, marker="o", markersize=4.0, color="#627D98", zorder=4)
        else:
            s = f"{v_real:+.1f}%".replace(".", ",")
            if v_plot < 0:
                ax2.text(v_plot - lim_t * 0.03, i, s, va="center", ha="right", fontsize=7.6, color="#102A43")
            else:
                ax2.text(v_plot + lim_t * 0.03, i, s, va="center", ha="left", fontsize=7.6, color="#102A43")

    ax2.set_title(
        f"(b) Tempo até a melhor solução\nWilcoxon: {fmt_p_pt(rt['p'])} | V/E/D: {rt['V']}/{rt['E']}/{rt['D']}",
        fontsize=9.2, fontweight="bold", color="#102A43", pad=10,
    )
    #ax2.set_xlabel(r"Variação no tempo (%)", fontsize=8.3, color="#1F2933")
    ax2.grid(axis="x", linestyle=":", color="#D9E2EC", zorder=0)

    # --- Painel (c): Gap na qualidade média do RKO (%) ---
    rr = res["average RKO"]
    vals_r = df["gap_rko_%"].values
    cores_r = ["#1B5E9E" if v < -1e-9 else ("#C0392B" if v > 1e-9 else "#9AA5B1") for v in vals_r]
    ax3.barh(y, vals_r, height=0.58, color=cores_r, alpha=0.90, zorder=3)
    ax3.axvline(0, color="#243B53", linewidth=1.0, zorder=2)

    max_abs_r = max(0.5, float(np.max(np.abs(vals_r))))
    lim_r = max(1.2, float(np.ceil(max_abs_r * 1.50 * 2.0) / 2.0))
    ax3.set_xlim(-lim_r, lim_r)

    for i, v in enumerate(vals_r):
        if abs(v) < 1e-9:
            ax3.plot(0, i, marker="o", markersize=4.0, color="#627D98", zorder=4)
        else:
            s = f"{v:+.2f}%".replace(".", ",")
            if v < 0:
                ax3.text(v - lim_r * 0.04, i, s, va="center", ha="right", fontsize=7.6, color="#102A43")
            else:
                ax3.text(v + lim_r * 0.04, i, s, va="center", ha="left", fontsize=7.6, color="#102A43")

    ax3.set_title(
        f"(c) Qualidade média do RKO\nWilcoxon: {fmt_p_pt(rr['p'])} | V/E/D: {rr['V']}/{rr['E']}/{rr['D']}",
        fontsize=9.2, fontweight="bold", color="#102A43", pad=10,
    )
    #ax3.set_xlabel(r"Gap (%) (negativo: $N_{\min}$ melhor)", fontsize=8.3, color="#1F2933")
    ax3.grid(axis="x", linestyle=":", color="#D9E2EC", zorder=0)

    # Eixo Y com os nomes reais das instâncias
    ax1.set_yticks(y)
    ax1.set_yticklabels(df[COL_INSTANCIA], fontsize=8.2, color="#1F2933")
    ax1.invert_yaxis()

    # Identifica os blocos contíguos de cada subconjunto para divisórias e rótulos à direita
    grupos = []
    inicio = 0
    for idx in range(1, len(df) + 1):
        if idx == len(df) or df.loc[idx, "subconjunto"] != df.loc[inicio, "subconjunto"]:
            grupos.append((df.loc[inicio, "subconjunto"], inicio, idx - 1))
            inicio = idx

    for ax in (ax1, ax2, ax3):
        for sp in ("top", "right"):
            ax.spines[sp].set_visible(False)
        ax.spines["left"].set_color("#CBD2D9")
        ax.spines["bottom"].set_color("#CBD2D9")
        for _, _, fim in grupos[:-1]:
            ax.axhline(fim + 0.5, color="#CBD2D9", linewidth=0.85, zorder=1)

    for nome_grupo, ini, fim in grupos:
        y_meio = (ini + fim) / 2.0
        ax3.text(
            1.03, y_meio, nome_grupo,
            transform=ax3.get_yaxis_transform(),
            va="center", ha="left", fontsize=8.4, fontweight="bold", color="#334E68",
        )

    legenda = [
        Line2D([0], [0], marker="o", color="w", markerfacecolor="#D95F02", markersize=7, label=r"Painel (a): $N_{\max}$"),
        Line2D([0], [0], marker="o", color="w", markerfacecolor="#1B5E9E", markersize=7, label=r"Painel (a): $N_{\min}$"),
        Patch(facecolor="#1B5E9E", label=r"Painéis (b, c): vantagem de $N_{\min}$"),
        Patch(facecolor="#C0392B", label=r"Painéis (b, c): vantagem de $N_{\max}$"),
    ]
    fig.legend(
        handles=legenda, loc="lower center", bbox_to_anchor=(0.5, 0.01),
        ncol=4, frameon=False, fontsize=8.5,
    )

    fig.subplots_adjust(bottom=0.12, top=0.86, left=0.20, right=0.90)
    plt.savefig(f"{prefixo_saida}.pdf", bbox_inches="tight")
    plt.savefig(f"{prefixo_saida}.png", dpi=300, bbox_inches="tight")
    plt.close(fig)
    print(f"\nFigura salva em: {prefixo_saida}.pdf e {prefixo_saida}.png")


def main():
    if len(sys.argv) < 3:
        print("Uso: python analisar_chaves_ociosas.py <baseline_nmax.csv> <resultados_nmin.csv>")
        sys.exit(1)

    df_nmax = carregar_csv(sys.argv[1])
    df_nmin = carregar_csv(sys.argv[2])
    df = preparar_tabela(df_nmax, df_nmin)
    res = imprimir_relatorio(df)
    gerar_figura(df, res)


if __name__ == "__main__":
    main()