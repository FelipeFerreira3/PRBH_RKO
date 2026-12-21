# PRBH_RKO
# RKO aplicado ao PRBH restrito

Implementação utilizada no TCC "[Problema de Realocação de Bobinas Heterogêneas Restrito: uma abordagem
com o Random-Key Optimizer]", desenvolvida sobre o framework **Random-Key Optimizer (RKO)** (https://github.com/zefilho/rko-solver).

## Créditos e Licença do Framework Base
Todo o núcleo do framework RKO é de autoria dos desenvolvedores originais (autores principais: Antonio A. Chaves e Mauricio G. C. Resende), disponibilizado sob a licença MIT (`Copyright (c) 2025 RKO solver`). O arquivo `LICENSE` e o arquivo de autores originais foram mantidos integralmente neste repositório.

### Referência
Ao utilizar o framework RKO em estudos acadêmicos, cite:

> Chaves, A.A., Resende, M.G.C., Schuetz, M.J.A., Brubaker, J.K., Katzgraber, H.G., Arruda, E.F., Silva, R.M.A. *A Random-Key Optimizer for Combinatorial Optimization*. Journal of Heuristics, v. 31, n. 4, p. 32, 2025.
> DOI: https://doi.org/10.1007/s10732-025-09568-z
> Technical Report: https://doi.org/10.48550/arXiv.2411.04293
## Contribuições e Arquivos Alterados neste Trabalho
* `[caminho/do/decoder]`: implementação do decodificador e das heurísticas construtivas adaptadas (LS, RI, ENAR-1p e MinMax) para o PRBH restrito.
* `verify.cpp`: verificador dedicado das soluções produzidas pelo RKO.
* `[outros arquivos modificados, se houver]`: breve descrição do que foi alterado.

*(Obs.: as instâncias de Ferreira (2026) não são redistribuídas neste repositório, caso não possuam autorização pública de compartilhamento.)*
