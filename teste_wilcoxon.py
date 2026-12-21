import re
import sys
import numpy as np
import pandas as pd
from scipy.stats import friedmanchisquare, wilcoxon, rankdata

ALPHA = 0.05

COL_INSTANCIA = "instancia"
COL_CONTROLE = "average RKO"
COLS_HEURISTICAS = ["LS", "RI", "ENAR", "MinMax"]
COL_GUROBI = "gurobi/HC"

CONJUNTOS = ["#A", "#B", "#C", "#D", "#E", "#F"]
CONJUNTOS_GUROBI = ["#A", "#B", "#C"]


def carregar_dados(caminho: str) -> pd.DataFrame:
    df = pd.read_csv(caminho, sep=None, engine="python", encoding="utf-8-sig")
    df.columns = [str(c).strip() for c in df.columns]

    cols_numericas = COLS_HEURISTICAS + [COL_CONTROLE, "best RKO", COL_GUROBI, "gurobi_time"]
    for col in cols_numericas:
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
    if "03s-10b" in s:
        return "#A"
    if "06s-25b" in s:
        return "#B"
    if "15s-50b" in s:
        return "#C"
    if "25s-100b" in s:
        return "#D"
    if "50s-200b" in s:
        return "#E"
    if "100s-500b" in s:
        return "#F"
    return "Outro"


def classificar_tipo(nome: str) -> str:
    m = re.search(r"-(\d+)b-(\d+)b-", str(nome))
    if not m:
        return "Outro"
    total_blocos, remover_blocos = int(m.group(1)), int(m.group(2))
    return "Total" if total_blocos == remover_blocos else "Parcial"


def rodar_wilcoxon(diff: np.ndarray):
    nz = diff[diff != 0]
    if len(nz) == 0:
        return 0.0, 1.0, 0
    metodo = "exact" if len(nz) <= 25 else "approx"
    try:
        res = wilcoxon(nz, alternative="two-sided", method=metodo)
    except TypeError:
        res = wilcoxon(nz, alternative="two-sided", mode=metodo)
    return float(res.statistic), float(res.pvalue), int(len(nz))


def ajustar_holm(p_valores: list[float]) -> list[float]:
    m = len(p_valores)
    ordem = np.argsort(p_valores)
    ajustados = np.zeros(m, dtype=float)
    acumulado = 0.0
    for rank_idx, orig_idx in enumerate(ordem):
        p_corr = min(1.0, p_valores[orig_idx] * (m - rank_idx))
        acumulado = max(acumulado, p_corr)
        ajustados[orig_idx] = acumulado
    return ajustados.tolist()


def fmt_p(p: float) -> str:
    return f"{p:.3e}" if p < 0.001 else f"{p:.4f}"


def calcular_gaps(controle_vals: np.ndarray, alvo_vals: np.ndarray):
    gap_ind = float(((controle_vals - alvo_vals) / alvo_vals * 100).mean())
    gap_soma = float((controle_vals.sum() - alvo_vals.sum()) / alvo_vals.sum() * 100)
    return gap_ind, gap_soma


def teste_friedman_e_holm(df: pd.DataFrame, controle: str, comparados: list[str], titulo: str):
    colunas = [controle] + comparados
    df_valido = df[colunas].dropna().copy()

    print(f"\n{'=' * 88}")
    print(f"{titulo} (n = {len(df_valido)}/{len(df)})")
    print(f"{'=' * 88}")

    if len(df_valido) < 2:
        print("-> Dados insuficientes.")
        return

    matriz = df_valido[colunas].values
    ranks_medios = np.array([rankdata(linha) for linha in matriz]).mean(axis=0)
    chi2, p_friedman = friedmanchisquare(*[df_valido[c].values for c in colunas])

    print(f"Friedman: chi2 = {chi2:.4f} | p-valor = {fmt_p(p_friedman)} (alpha = {ALPHA})")
    for col, rk in zip(colunas, ranks_medios):
        print(f"  {col:14s} | Rank médio: {rk:.4f} | Média: {df_valido[col].mean():.2f}")

    if p_friedman >= ALPHA:
        print("-> Friedman NÃO significativo (p >= alpha). Pós-teste não aplicado.")
        return

    print(f"\nPós-teste Wilcoxon vs. {controle} (correção de Holm):")
    resultados = []
    for comp in comparados:
        c_vals = df_valido[controle].values
        a_vals = df_valido[comp].values
        diff = a_vals - c_vals
        w_stat, p_raw, _ = rodar_wilcoxon(diff)
        gap_ind, gap_soma = calcular_gaps(c_vals, a_vals)
        resultados.append({
            "metodo": comp,
            "v": int(np.sum(diff > 0)),
            "e": int(np.sum(diff == 0)),
            "d": int(np.sum(diff < 0)),
            "gap_ind": gap_ind,
            "gap_soma": gap_soma,
            "W": w_stat,
            "p_raw": p_raw,
        })

    for r, ph in zip(resultados, ajustar_holm([r["p_raw"] for r in resultados])):
        r["p_holm"] = ph

    resultados.sort(key=lambda x: x["p_holm"])
    for r in resultados:
        sig = "SIM" if r["p_holm"] < ALPHA else "NÃO"
        print(
            f"  vs {r['metodo']:8s} | V/E/D: {r['v']:3d}/{r['e']:2d}/{r['d']:2d} "
            f"| Gap(ind): {r['gap_ind']:+6.2f}% | Gap(soma): {r['gap_soma']:+6.2f}% "
            f"| W={r['W']:5.1f} | p_Holm={fmt_p(r['p_holm'])} | Sig: {sig}"
        )


def resumo_friedman_por_configuracao(df: pd.DataFrame, controle: str, comparados: list[str], conjuntos: list[str]):
    """Tabela compacta com Friedman + p_Holm em cada uma das 12 configurações."""
    colunas = [controle] + comparados
    print(f"\n{'=' * 102}")
    print("1B. Friedman + Wilcoxon/Holm por configuração (12 configurações: #A-#F x Parcial/Total)")
    print(f"{'=' * 102}")
    print(f"{'Configuração':12s} | {'n':>3s} | {'chi2':>6s} | {'p_Fried':>9s} | {'Rk RKO':>6s} | {'pH LS':>8s} | {'pH RI':>8s} | {'pH ENAR':>8s} | {'pH MinMax':>9s}")
    print("-" * 102)

    for conj in conjuntos:
        for tipo in ["Parcial", "Total"]:
            sub = df[(df["conjunto"] == conj) & (df["tipo"] == tipo)][colunas].dropna()
            if len(sub) < 2:
                continue
            matriz = sub.values
            rank_rko = np.array([rankdata(linha) for linha in matriz]).mean(axis=0)[0]
            chi2, p_f = friedmanchisquare(*[sub[c].values for c in colunas])

            if p_f < ALPHA:
                p_raws = [rodar_wilcoxon(sub[h].values - sub[controle].values)[1] for h in comparados]
                p_holms = ajustar_holm(p_raws)
                ph_strs = [fmt_p(p) for p in p_holms]
            else:
                ph_strs = ["---"] * len(comparados)

            print(
                f"{conj + ' ' + tipo:12s} | {len(sub):3d} | {chi2:6.2f} | {fmt_p(p_f):>9s} | {rank_rko:6.2f} "
                f"| {ph_strs[0]:>8s} | {ph_strs[1]:>8s} | {ph_strs[2]:>8s} | {ph_strs[3]:>9s}"
            )


def imprimir_linha_wilcoxon(rotulo: str, sub: pd.DataFrame, controle: str, alvo: str):
    if len(sub) == 0:
        return
    c_vals = sub[controle].values
    a_vals = sub[alvo].values
    diff = a_vals - c_vals
    w_stat, p_val, _ = rodar_wilcoxon(diff)
    gap_ind, gap_soma = calcular_gaps(c_vals, a_vals)
    sig = "SIM" if p_val < ALPHA else "NÃO"
    print(
        f"  {rotulo:12s} (n={len(sub):3d}) | Médias: {c_vals.mean():6.2f} vs {a_vals.mean():6.2f} "
        f"| V/E/D: {int(np.sum(diff>0)):2d}/{int(np.sum(diff==0)):2d}/{int(np.sum(diff<0)):2d} "
        f"| Gap(ind): {gap_ind:+6.2f}% | Gap(soma): {gap_soma:+6.2f}% "
        f"| W={w_stat:5.1f} | p={fmt_p(p_val)} | {sig}"
    )


def analise_pareada_configuracoes(df: pd.DataFrame, controle: str, alvo: str, titulo: str, conjuntos: list[str]):
    print(f"\n{'=' * 96}")
    print(titulo)
    print(f"{'=' * 96}")

    imprimir_linha_wilcoxon("GERAL", df[[controle, alvo]].dropna(), controle, alvo)
    print()
    for conj in conjuntos:
        for tipo in ["Parcial", "Total"]:
            sub = df[(df["conjunto"] == conj) & (df["tipo"] == tipo)][[controle, alvo]].dropna()
            imprimir_linha_wilcoxon(f"{conj} {tipo}", sub, controle, alvo)


def main():
    if len(sys.argv) < 2:
        print("Uso: python testes_estatisticos.py <arquivo.csv>")
        sys.exit(1)

    df = carregar_dados(sys.argv[1])
    df["conjunto"] = df[COL_INSTANCIA].apply(classificar_conjunto)
    df["tipo"] = df[COL_INSTANCIA].apply(classificar_tipo)
    df["MelhorHeuristica"] = df[COLS_HEURISTICAS].min(axis=1, skipna=True)

    # 1) Friedman + Holm: Geral e resumo das 12 configurações
    teste_friedman_e_holm(
        df,
        COL_CONTROLE,
        COLS_HEURISTICAS,
        "1A. Friedman + Holm GERAL (average RKO vs. Heurísticas individuais)",
    )
    resumo_friedman_por_configuracao(df, COL_CONTROLE, COLS_HEURISTICAS, CONJUNTOS)

    # 2) Wilcoxon: average RKO vs. Melhor Heurística (Geral + 12 configurações)
    analise_pareada_configuracoes(
        df,
        COL_CONTROLE,
        "MelhorHeuristica",
        "2. Wilcoxon Pareado: average RKO vs. Melhor Heurística (Geral + 12 configurações)",
        conjuntos=CONJUNTOS,
    )

    # 3) Wilcoxon: average RKO vs. Gurobi (SOMENTE #A, #B e #C -> Geral + 6 configurações)
    if COL_GUROBI in df.columns:
        df_gurobi = df[df["conjunto"].isin(CONJUNTOS_GUROBI)].copy()
        analise_pareada_configuracoes(
            df_gurobi,
            COL_CONTROLE,
            COL_GUROBI,
            "3. Wilcoxon Pareado: average RKO vs. Gurobi (APENAS #A, #B e #C -> 6 configurações)",
            conjuntos=CONJUNTOS_GUROBI,
        )


if __name__ == "__main__":
    main()