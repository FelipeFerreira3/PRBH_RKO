import matplotlib.pyplot as plt
import numpy as np
from matplotlib.patches import Patch

# 1. Cole aqui as médias por subconjunto das 4 heurísticas (calculadas entre si por instância; soma = 1.0)
dados_heuristicas = {
    "#A (Parcial)": [0.265428571428571,	0.2115,	0.290571428571429,	0.2325],
    "#A (Total)":   [0.222507936507937,	0.27154012345679,	0.270496472663139,	0.235455467372134],
    "#B (Parcial)": [0.275036907536908,	0.250952408702409,	0.211365967365967,	0.262644716394716],
    "#B (Total)":   [0.231370558749816,	0.239269183989385,	0.240223020787262,	0.289137236473537],
    "#C (Parcial)": [0.2362586996337,	0.274577630702631,	0.243448343323343,	0.245715326340326],
    "#C (Total)":   [0.0581140331755072,	0.175105856520811,	0.189230991267782,	0.5775491190359],
    "#D (Parcial)": [0.144075472854397,	0.21676659841725,	0.194660893269324,	0.44449703545903],
    "#D (Total)":   [0.0219236132434072,	0.247347491815132,	0.381203003522222,	0.349525891419239],
    "#E (Parcial)": [0.160971682468978,	0.271832297935249,	0.287989751171238,	0.279206268424535],
    "#E (Total)":   [0.00287187043041516,	0.339048280629436,	0.178333652130241,	0.479746196809908],
    "#F (Parcial)": [0.00550991859913054,	0.263312465651798,	0.241768614529711,	0.489409001219361],
    "#F (Total)":   [0.00178582858706227,	0.480963667376533,	0.269511574383826,	0.247738929652578],
}


# 2. Médias por subconjunto das chaves ociosas (em relação ao total com N; valores já corretos)
dados_ociosas = {
    "#A (Parcial)": 0.0533333333333333,
    "#A (Total)":   0.112333333333333,
    "#B (Parcial)": 0.0620833333333333,
    "#B (Total)":   0.199986623026097,
    "#C (Parcial)": 0.125261390656127,
    "#C (Total)":   0.168592871851722,
    "#D (Parcial)": 0.0979313151470592,
    "#D (Total)":   0.23075595651319,
    "#E (Parcial)": 0.116203966291457,
    "#E (Total)":   0.22164072717543,
    "#F (Parcial)": 0.174150292634767,
    "#F (Total)":   0.322914285062905,
}

conjuntos = list(dados_heuristicas.keys())
matriz_heur = np.array(list(dados_heuristicas.values())) * 100.0
chaves_ociosas = np.array([dados_ociosas[c] for c in conjuntos]) * 100.0

# ==============================================================================
# GRÁFICO 1: Distribuição relativa entre as 4 heurísticas
# ==============================================================================
nomes_heuristicas = ["Lowest-Slot", "Reshuffling Index", "ENAR-1p", "Min-Max"]
cores_heur = ["#2b3a4a", "#3f6c8e", "#6baed6", "#e69f00"]

fig1, ax1 = plt.subplots(figsize=(8.5, 0.52 * len(conjuntos) + 1.5))
esquerda = np.zeros(len(conjuntos))

for i in range(4):
    valores = matriz_heur[:, i]
    ax1.barh(
        conjuntos,
        valores,
        left=esquerda,
        height=0.62,
        label=nomes_heuristicas[i],
        color=cores_heur[i],
        edgecolor="white",
        linewidth=0.8,
    )
    for j, val in enumerate(valores):
        if val >= 5.0:
            cor_texto = "white" if i in [0, 1] else "black"
            ax1.text(
                esquerda[j] + val / 2.0,
                j,
                f"{val:.1f}%".replace(".", ","),
                va="center",
                ha="center",
                fontsize=8.5,
                color=cor_texto,
                fontweight="bold",
            )
    esquerda += valores

ax1.set_xlim(0, 100)
ax1.set_xlabel("Proporção relativa entre decisões efetivas (%)", fontsize=10)
ax1.invert_yaxis()
ax1.spines["top"].set_visible(False)
ax1.spines["right"].set_visible(False)
ax1.legend(loc="upper center", bbox_to_anchor=(0.5, 1.15), ncol=4, frameon=False, fontsize=9.5)

plt.tight_layout()
plt.savefig("grafico_heuristicas.pdf", bbox_inches="tight")
plt.show()

# ==============================================================================
# GRÁFICO 2: Percentual médio de chaves ociosas
# ==============================================================================
cores_ociosas = ["#8c9ba5" if "Parcial" in c else "#3f6c8e" for c in conjuntos]

fig2, ax2 = plt.subplots(figsize=(8.0, 0.48 * len(conjuntos) + 1.3))
y_pos = np.arange(len(conjuntos))

ax2.barh(y_pos, chaves_ociosas, height=0.60, color=cores_ociosas, edgecolor="white", linewidth=0.8)

for j, val in enumerate(chaves_ociosas):
    ax2.text(
        val + 0.6,
        j,
        f"{val:.1f}%".replace(".", ","),
        va="center",
        ha="left",
        fontsize=8.5,
        color="#222222",
        fontweight="bold",
    )

ax2.set_yticks(y_pos)
ax2.set_yticklabels(conjuntos)
ax2.set_xlim(0, max(chaves_ociosas) * 1.18)
ax2.set_xlabel("Chaves de decisão ociosas em relação ao limite $N$ (%)", fontsize=10)
ax2.invert_yaxis()
ax2.spines["top"].set_visible(False)
ax2.spines["right"].set_visible(False)
ax2.grid(axis="x", linestyle="--", alpha=0.35)
ax2.set_axisbelow(True)

legenda_cenarios = [
    Patch(facecolor="#8c9ba5", label="Retirada parcial"),
    Patch(facecolor="#3f6c8e", label="Retirada total"),
]
ax2.legend(handles=legenda_cenarios, loc="upper center", bbox_to_anchor=(0.5, 1.14), ncol=2, frameon=False, fontsize=9.5)

plt.tight_layout()
plt.savefig("grafico_chaves_ociosas.pdf", bbox_inches="tight")
plt.show()