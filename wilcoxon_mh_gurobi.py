import re
import sys
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.gridspec import GridSpec
from matplotlib.patches import Patch
from scipy.stats import wilcoxon

ALPHA = 0.05
COL_INSTANCIA = "instancia"
COL_CONTROLE = "average RKO"
COLS_HEURISTICAS = ["LS", "RI", "ENAR", "MinMax"]
COL_GUROBI = "gurobi/HC"
CONJUNTOS_TODOS = ["#A", "#B", "#C", "#D", "#E", "#F"]
CONJUNTOS_GUROBI = ["#A", "#B", "#C"]


def carregar_dados(caminho: str) -> pd.DataFrame:
    df = pd.read_csv(caminho, sep=None, engine="python", encoding="utf-8-sig")
    df.columns = [str(c).strip() for c in df.columns]

    for col in COLS_HEURISTICAS + [COL_CONTROLE, COL_GUROBI]:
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


def classificar_conjunto(nome: str) -> str:
    s = str(nome)
    mapa = [
        ("03s-10b", "#A"), ("06s-25b", "#B"), ("15s-50b", "#C"),
        ("25s-100b", "#D"), ("50s-200b", "#E"), ("100s-500b", "#F"),
    ]
    for chave, rotulo in mapa:
        if chave in s:
            return rotulo
    return "Outro"


def classificar_tipo(nome: str) -> str:
    m = re.search(r"-(\d+)b-(\d+)b-", str(nome))
    if not m:
        return "Outro"
    return "Total" if int(m.group(1)) == int(m.group(2)) else "Parcial"


def rodar_wilcoxon(diff: np.ndarray) -> float:
    nz = diff[diff != 0]
    if len(nz) == 0:
        return 1.0
    metodo = "exact" if len(nz) <= 25 else "approx"
    try:
        res = wilcoxon(nz, alternative="two-sided", method=metodo)
    except TypeError:
        res = wilcoxon(nz, alternative="two-sided", mode=metodo)
    return float(res.pvalue)


def resumir_bloco(sub_all: pd.DataFrame, controle: str, alvo: str, rotulo: str) -> tuple:
    n_tot = len(sub_all)
    sub = sub_all[[controle, alvo]].dropna()
    n_val = len(sub)
    c_vals = sub[controle].values
    a_vals = sub[alvo].values
    diff = a_vals - c_vals  # > 0 => RKO melhor (menos realocações)

    gap = float(((c_vals - a_vals) / a_vals * 100).mean())
    v = int(np.sum(diff > 0))
    e = int(np.sum(diff == 0))
    d = int(np.sum(diff < 0))
    p = rodar_wilcoxon(diff)
    return (rotulo, n_val, n_tot, gap, v, e, d, p)


def coletar_estatisticas(df: pd.DataFrame, alvo: str, conjuntos: list[str], rotulo_geral: str) -> list[tuple]:
    linhas = []
    for conj in conjuntos:
        for tipo in ["Parcial", "Total"]:
            sub = df[(df["conjunto"] == conj) & (df["tipo"] == tipo)]
            linhas.append(resumir_bloco(sub, COL_CONTROLE, alvo, f"{conj} {tipo}"))

    sub_geral = df[df["conjunto"].isin(conjuntos)]
    linhas.append(resumir_bloco(sub_geral, COL_CONTROLE, alvo, rotulo_geral))
    return linhas


def fmt_p_pt(p: float) -> str:
    if p < 0.001:
        return "p < 0,001"
    return f"p = {p:.4f}".replace(".", ",")


def fmt_gap_pt(g: float) -> str:
    if abs(g) < 0.005:
        return "0,00%"
    return f"{g:+.2f}%".replace(".", ",")


def plotar_painel(ax_bar, ax_txt, linhas, titulo, xmin, xmax, mostrar_xlabel=False):
    n_rows = len(linhas)
    y_pos = list(range(n_rows - 1)) + [n_rows - 0.45]
    y_lim = (y_pos[-1] + 0.65, -0.65)  # eixo Y invertido

    for y, (rotulo, n_val, n_tot, gap, v, e, d, p) in zip(y_pos, linhas):
        eh_geral = rotulo.startswith("Geral")
        sig = p < ALPHA

        if sig and gap < 0:
            cor = "#1B5E9E"
        elif sig and gap > 0:
            cor = "#C0392B"
        else:
            cor = "#829AB1" if eh_geral else "#BCCCDC"

        borda = "#102A43" if eh_geral else "none"
        lw = 1.0 if eh_geral else 0.0

        ax_bar.barh(y, gap, height=0.62, color=cor, edgecolor=borda, linewidth=lw, zorder=3)
        if abs(gap) < 0.05:
            ax_bar.plot(0, y, marker="o", markersize=4.5, color="#486581", zorder=4)

        txt = f"{fmt_gap_pt(gap):>7s}   {v:2d}/{e:2d}/{d:2d}   {fmt_p_pt(p)}"
        peso = "bold" if (sig or eh_geral) else "normal"
        cor_txt = "#102A43" if (sig or eh_geral) else "#486581"
        ax_txt.text(
            0.02, y, txt, va="center", ha="left", fontsize=8.5,
            fontfamily="DejaVu Sans Mono", fontweight=peso, color=cor_txt,
        )

    # Separador tracejado antes da linha Geral
    div_y = n_rows - 1.22
    ax_bar.axhline(div_y, color="#9AA5B1", linestyle="--", linewidth=0.9, zorder=2)
    ax_txt.axhline(div_y, color="#D9E2EC", linestyle="--", linewidth=0.9)
    ax_bar.axvline(0, color="#243B53", linewidth=1.0, zorder=2)

    y_labels = [
        f"{rot} (n={nv}/{nt})" if nv < nt else rot
        for rot, nv, nt, *_ in linhas
    ]
    ax_bar.set_yticks(y_pos)
    ax_bar.set_yticklabels(y_labels, fontsize=8.9, color="#1F2933")
    for tick, (rot, *_) in zip(ax_bar.get_yticklabels(), linhas):
        if rot.startswith("Geral"):
            tick.set_fontweight("bold")

    ax_bar.set_ylim(y_lim)
    ax_bar.set_xlim(xmin, xmax)
    ax_bar.grid(axis="x", linestyle=":", color="#D9E2EC", zorder=0)
    ax_bar.set_axisbelow(True)
    ax_bar.set_title(titulo, fontsize=10.2, fontweight="bold", loc="left", pad=10, color="#102A43")

    for sp in ("top", "right"):
        ax_bar.spines[sp].set_visible(False)
    ax_bar.spines["left"].set_color("#CBD2D9")
    ax_bar.spines["bottom"].set_color("#CBD2D9")

    if mostrar_xlabel:
        ax_bar.set_xlabel(
            "Gap médio do RKO (%) — valores negativos indicam vantagem do RKO",
            fontsize=9.0, labelpad=8, color="#1F2933",
        )

    ax_txt.set_ylim(y_lim)
    ax_txt.set_xlim(0, 1)
    ax_txt.axis("off")
    ax_txt.set_title(
        "   Gap      V/E/D     p-valor", fontsize=8.5,
        fontfamily="DejaVu Sans Mono", fontweight="bold",
        loc="left", pad=10, color="#334E68",
    )


def gerar_figura(df: pd.DataFrame, prefixo_saida: str = "fig_wilcoxon_gaps"):
    linhas_bh = coletar_estatisticas(df, "MelhorHeuristica", CONJUNTOS_TODOS, "Geral (#A–#F)")
    linhas_gurobi = coletar_estatisticas(df, COL_GUROBI, CONJUNTOS_GUROBI, "Geral (#A–#C)")

    all_gaps = [r[3] for r in linhas_bh + linhas_gurobi]
    xmin = min(-10.0, float(np.floor(min(all_gaps) - 1.0)))
    xmax = max(4.0, float(np.ceil(max(all_gaps) + 0.8)))

    plt.rcParams.update({"font.family": "DejaVu Sans"})
    fig = plt.figure(figsize=(10.2, 8.6))
    gs = GridSpec(
        2, 2, figure=fig,
        width_ratios=[1.50, 1.05],
        height_ratios=[13.6, 7.6],
        hspace=0.30, wspace=0.04,
    )

    ax1_bar = fig.add_subplot(gs[0, 0])
    ax1_txt = fig.add_subplot(gs[0, 1])
    ax2_bar = fig.add_subplot(gs[1, 0])
    ax2_txt = fig.add_subplot(gs[1, 1])

    plotar_painel(
        ax1_bar, ax1_txt, linhas_bh,
        "(a) RKO (média) vs. Melhor Heurística (#A–#F)",
        xmin, xmax, mostrar_xlabel=False,
    )
    plotar_painel(
        ax2_bar, ax2_txt, linhas_gurobi,
        "(b) RKO (média) vs. Gurobi (#A–#C)",
        xmin, xmax, mostrar_xlabel=True,
    )

    ticks = np.arange(int(np.ceil(xmin / 2) * 2), int(np.floor(xmax / 2) * 2) + 1, 2)
    for ax in (ax1_bar, ax2_bar):
        ax.set_xticks(ticks)
        ax.set_xticklabels([f"{t:+d}%" if t > 0 else f"{t:d}%" for t in ticks], fontsize=8.4)

    legenda = [
        Patch(facecolor="#1B5E9E", edgecolor="none", label="RKO significativamente superior (p < 0,05)"),
        Patch(facecolor="#BCCCDC", edgecolor="none", label="Sem diferença estatisticamente significativa (p ≥ 0,05)"),
    ]
    fig.legend(
        handles=legenda, loc="lower center", bbox_to_anchor=(0.5, 0.01),
        ncol=2, frameon=False, fontsize=8.9,
    )

    fig.subplots_adjust(bottom=0.10, top=0.94, left=0.19, right=0.99)
    plt.savefig(f"{prefixo_saida}.pdf", bbox_inches="tight")
    plt.savefig(f"{prefixo_saida}.png", dpi=300, bbox_inches="tight")
    plt.close(fig)
    print(f"Salvo: {prefixo_saida}.pdf e {prefixo_saida}.png")


def main():
    if len(sys.argv) < 2:
        print("Uso: python gerar_fig2_wilcoxon.py <arquivo.csv>")
        sys.exit(1)

    df = carregar_dados(sys.argv[1])
    df["conjunto"] = df[COL_INSTANCIA].apply(classificar_conjunto)
    df["tipo"] = df[COL_INSTANCIA].apply(classificar_tipo)
    df["MelhorHeuristica"] = df[COLS_HEURISTICAS].min(axis=1, skipna=True)
    gerar_figura(df)


if __name__ == "__main__":
    main()