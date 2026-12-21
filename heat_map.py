import re
import sys
import numpy as np
import pandas as pd
import matplotlib.pyplot as plt
from matplotlib.colors import ListedColormap, BoundaryNorm
from matplotlib.patches import Patch
from scipy.stats import friedmanchisquare, wilcoxon, rankdata

ALPHA = 0.05
COL_INSTANCIA = "instancia"
COL_CONTROLE = "average RKO"
COLS_HEURISTICAS = ["LS", "RI", "ENAR", "MinMax"]
ROTULOS_HEURISTICAS = ["LS", "RI", "ENAR-1p", "MinMax"]
CONJUNTOS = ["#A", "#B", "#C", "#D", "#E", "#F"]


def carregar_dados(caminho: str) -> pd.DataFrame:
    df = pd.read_csv(caminho, sep=None, engine="python", encoding="utf-8-sig")
    df.columns = [str(c).strip() for c in df.columns]

    for col in COLS_HEURISTICAS + [COL_CONTROLE]:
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


def ajustar_holm(p_valores: list[float]) -> list[float]:
    m = len(p_valores)
    ordem = np.argsort(p_valores)
    ajustados = np.zeros(m, dtype=float)
    acumulado = 0.0
    for rank_idx, orig_idx in enumerate(ordem):
        acumulado = max(acumulado, min(1.0, p_valores[orig_idx] * (m - rank_idx)))
        ajustados[orig_idx] = acumulado
    return ajustados.tolist()


def gerar_figura(df: pd.DataFrame, prefixo_saida: str = "fig_friedman_holm_config"):
    colunas = [COL_CONTROLE] + COLS_HEURISTICAS
    matriz_cat = []
    matriz_txt = []
    y_labels = []

    for conj in CONJUNTOS:
        for tipo in ["Parcial", "Total"]:
            sub = df[(df["conjunto"] == conj) & (df["tipo"] == tipo)][colunas].dropna()
            ranks = np.array([rankdata(row) for row in sub.values]).mean(axis=0)
            rk_rko = ranks[0]
            _, p_f = friedmanchisquare(*[sub[c].values for c in colunas])

            p_raws = [rodar_wilcoxon(sub[h].values - sub[COL_CONTROLE].values) for h in COLS_HEURISTICAS]
            p_holms = ajustar_holm(p_raws)

            linha_cat = []
            linha_txt = []
            for h, ph in zip(COLS_HEURISTICAS, p_holms):
                diff = sub[h].values - sub[COL_CONTROLE].values
                v = int(np.sum(diff > 0))
                e = int(np.sum(diff == 0))
                d = int(np.sum(diff < 0))
                gap = float(((sub[COL_CONTROLE].values - sub[h].values) / sub[h].values * 100).mean())

                if p_f < ALPHA and ph < 0.01:
                    cat = 2
                elif p_f < ALPHA and ph < ALPHA:
                    cat = 1
                else:
                    cat = 0

                p_str = f"{ph:.4f}".replace(".", ",")
                g_str = f"{gap:+.2f}%".replace(".", ",")
                linha_cat.append(cat)
                linha_txt.append((f"p = {p_str}", f"{g_str} ({v}/{e}/{d})", cat))

            matriz_cat.append(linha_cat)
            matriz_txt.append(linha_txt)

            rk_str = f"{rk_rko:.2f}".replace(".", ",")
            n_info = f"n={len(sub)}, " if len(sub) < 10 else ""
            y_labels.append(f"{conj} {tipo}  ({n_info}rank {rk_str})")

    matriz_cat = np.array(matriz_cat)

    plt.rcParams.update({"font.family": "DejaVu Sans"})
    fig, ax = plt.subplots(figsize=(9.4, 7.0))

    cmap = ListedColormap(["#F1F3F5", "#74A9CF", "#1B5E9E"])
    norm = BoundaryNorm([-0.5, 0.5, 1.5, 2.5], cmap.N)
    ax.imshow(matriz_cat, cmap=cmap, norm=norm, aspect="auto")

    for i in range(matriz_cat.shape[0]):
        for j in range(matriz_cat.shape[1]):
            l1, l2, cat = matriz_txt[i][j]
            cor = "white" if cat == 2 else "#1F2933"
            peso = "bold" if cat > 0 else "normal"
            ax.text(j, i - 0.14, l1, ha="center", va="center", color=cor, fontsize=9.0, fontweight=peso)
            ax.text(j, i + 0.21, l2, ha="center", va="center", color=cor, fontsize=7.6, alpha=0.92)

    ax.set_xticks(range(len(ROTULOS_HEURISTICAS)))
    ax.set_xticklabels(ROTULOS_HEURISTICAS, fontsize=10.5, fontweight="bold", color="#1F2933")
    ax.xaxis.tick_top()

    ax.set_yticks(range(len(y_labels)))
    ax.set_yticklabels(y_labels, fontsize=9.0, color="#1F2933")

    # Grade branca entre células
    ax.set_xticks(np.arange(-0.5, len(ROTULOS_HEURISTICAS), 1), minor=True)
    ax.set_yticks(np.arange(-0.5, len(y_labels), 1), minor=True)
    ax.grid(which="minor", color="white", linestyle="-", linewidth=2.0)
    ax.tick_params(which="minor", bottom=False, left=False, top=False)
    ax.tick_params(which="major", length=0, pad=6)

    # Separador discreto entre conjuntos (#A | #B | #C | #D | #E | #F)
    for i in range(2, len(y_labels), 2):
        ax.axhline(i - 0.5, color="#9AA5B1", linewidth=1.1)

    for spine in ax.spines.values():
        spine.set_visible(False)

    legenda = [
        Patch(facecolor="#1B5E9E", edgecolor="none", label=r"$p_{\mathrm{Holm}} < 0{,}01$ (RKO superior)"),
        Patch(facecolor="#74A9CF", edgecolor="none", label=r"$0{,}01 \leq p_{\mathrm{Holm}} < 0{,}05$ (RKO superior)"),
        Patch(facecolor="#F1F3F5", edgecolor="#CBD2D9", label=r"$p_{\mathrm{Holm}} \geq 0{,}05$ (sem dif. sig.)"),
    ]
    ax.legend(
        handles=legenda,
        loc="lower center",
        bbox_to_anchor=(0.5, -0.10),
        ncol=3,
        frameon=False,
        fontsize=8.8,
    )

    plt.tight_layout()
    plt.savefig(f"{prefixo_saida}.pdf", bbox_inches="tight")
    plt.savefig(f"{prefixo_saida}.png", dpi=300, bbox_inches="tight")
    plt.close(fig)
    print(f"Salvo: {prefixo_saida}.pdf e {prefixo_saida}.png")


def main():
    if len(sys.argv) < 2:
        print("Uso: python gerar_fig1_friedman_holm.py <arquivo.csv>")
        sys.exit(1)

    df = carregar_dados(sys.argv[1])
    df["conjunto"] = df[COL_INSTANCIA].apply(classificar_conjunto)
    df["tipo"] = df[COL_INSTANCIA].apply(classificar_tipo)
    gerar_figura(df)


if __name__ == "__main__":
    main()