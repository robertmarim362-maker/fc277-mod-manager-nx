# FC27-Gemini-Patcher

Homebrew gráfico em C++17 para Nintendo Switch. A interface SDL2 em 1280x720
usa a fonte compartilhada do sistema e permite solicitar propostas ao Google
Gemini, organizar a biblioteca e exportar arquivos de override para o LayeredFS
do Atmosphère.

## Instalação

Baixe `FC27-Gemini-Patcher.nro` no artifact da GitHub Action e coloque-o em:

```text
sdmc:/switch/FC27-Gemini-Patcher/FC27-Gemini-Patcher.nro
```

Inicie o Homebrew Menu e abra o aplicativo. Para executar homebrew com a memória
completa disponível, use o **Title Override**: mantenha **R** pressionado ao
abrir um jogo e selecione o Homebrew Menu.

## Configuração da API e do jogo

Na primeira inicialização, o aplicativo cria
`sdmc:/switch/FC27-Gemini-Patcher/config.json`. Edite-o no computador ou em um
gerenciador de arquivos do console:

```json
{
  "api_key": "SUA_CHAVE_DO_GOOGLE_AI_STUDIO",
  "title_id": "0100000000000000",
  "model": "gemini-2.5-flash"
}
```

Crie uma chave no Google AI Studio e mantenha-a privada. Troque `title_id` pelo
Title ID da versão do EA Sports FC 27 instalada no console (16 caracteres
hexadecimais). O valor inicial é apenas um exemplo, não uma identificação
confirmada do jogo.

O cliente usa HTTPS com validação de certificado habilitada. Se o console ou a
versão de `switch-curl` não tiver uma cadeia de certificados confiável, a
requisição falhará explicitamente; não desative a validação TLS, pois isso pode
expor sua chave de API. Na primeira inicialização, o aplicativo cria
`sdmc:/switch/FC27-Gemini-Patcher/cacert.pem` com as raízes Google Trust
Services GTS Root R1 e GTS Root R4 e aponta o `curl` para esse bundle. Um
arquivo `cacert.pem` que já exista não é sobrescrito.

## Uso

A tela apresenta um cabeçalho com rede, status da chave, Title ID e bateria,
uma barra lateral com as quatro seções e cartões para as ações disponíveis.
Navegue pelas abas e cartões com o D-Pad ou analógico esquerdo; a tela de toque
seleciona abas e cartões.

- **Gerar Patch (IA):** pressione **A** no cartão principal para abrir o teclado
  nativo e digitar um pedido de até 500 caracteres. Cartões recentes permitem
  repetir pedidos anteriores.
- **Presets Rapidos:** selecione um dos quatro cartões para enviar o pedido ao
  Gemini.
- **Patches Salvos:** **A** ativa o patch selecionado, **X** desativa os arquivos
  gerados pelo aplicativo, **Y** abre seus detalhes e **Minus** exclui o JSON da
  biblioteca. A exclusão não remove arquivos já ativos.
- **Configuracoes:** **A** no cartão Title ID abre o teclado; os outros cartões
  mostram o status da chave, testam a conexão HTTPS ou informam o bundle CA.
- **B** abre o relatório do último patch e fecha relatórios/modais; use Cima/Baixo
  para percorrer o texto.
- **Esquerda/Direita** alterna o foco entre barra lateral e conteúdo; **L/R**
  troca rapidamente de seção. **+** encerra o aplicativo.

Durante chamadas ao Gemini, uma janela de carregamento permanece animada. A
interface é renderizada a 60 FPS e usa a fonte compartilhada padrão do Horizon,
sem depender de arquivos de fonte no SD.

Os JSONs gerados ficam em
`sdmc:/switch/FC27-Gemini-Patcher/patches/`; o último também é salvo como
`last_patch.json`. Ao aplicar um patch, o programa cria:

```text
sdmc:/atmosphere/contents/<TITLE_ID>/romfs/
├── ai_patch_manifest.json
├── locale.ini
├── data/fifarna/lua/assets/ai_squad_overrides.lua
└── data/locale/ai_patch_strings.txt
```

Desative os arquivos gerados com **X** no gerenciador antes de remover o cartão
SD. O exportador só remove esses quatro caminhos e não apaga outros arquivos ou
mods.

## Compatibilidade do jogo

O aplicativo valida o JSON e gera as tabelas Lua e os arquivos de localização
solicitados, mas não contém formatos proprietários de elenco do FC 27 nem um
loader de mods do jogo. A existência desses caminhos não garante que a versão
Switch do jogo os consuma: confirme a compatibilidade do formato e mantenha um
backup dos dados. As respostas do Gemini são propostas, não patches oficiais ou
testados.

## Build

A workflow roda em `devkitpro/devkita64:latest` em pushes para `main` e pode ser
iniciada manualmente. Ela usa somente as ferramentas e bibliotecas já presentes
na imagem, executa `make clean && make`, verifica o `.nro` e publica o arquivo
como artifact. O parser JSON próprio usa apenas a STL do C++17.
O Makefile também liga SDL2, SDL2_ttf, FreeType e as bibliotecas gráficas
disponíveis na imagem.
