# Computação Gráfica e Visualização I (INF01047) - INF/UFRGS

Este repositório contém o código base para o trabalho final. O enunciado completo do trabalho final está no Moodle:

https://moodle.ufrgs.br/mod/assign/view.php?id=6302370



Obs: O uso de IA para escrever o relatório é proibido
-Um parágrafo descrevendo a aplicação que foi desenvolvida.
-Uma descrição da funcionalidade extra implementada pela dupla, conforme definida no arquivo SPEC.md.
- Parágrafo listando as contribuições de cada membro da dupla para o trabalho;
- Parágrafo curto indicando se a dupla fez uso do ChatGPT (ou alguma outra ferramenta similar, como Claude, Gemini, LLaMa, GitHub Copilot, OpenAI Codex, etc.) para desenvolvimento do trabalho, descrevendo como a ferramenta foi utilizada e para quais partes do trabalho. O parágrafo deve também incluir uma análise crítica descrevendo quão útil a dupla achou a ferramenta, onde ela auxiliou e onde ela não auxiliou adequadamente;
- No mínimo duas imagens mostrando o funcionamento da aplicação;
- Um manual descrevendo a utilização da aplicação (atalhos de teclado, etc.);
- Explicação de todos os passos necessários para compilação e execução da aplicação;
- Identificação de qualquer arquivo extra necessário que não esteja disponível no repositório GitHub, acompanhada de instruções explícitas para obtê-lo, por exemplo, através do Moodle, da fonte original ou de um link para uma pasta no Google Drive;


## Aplicação desenvolvida - INFNAF
A aplicação desenvolvida é um jogo completamente novo, com mecânicas e estética inspiradas nos jogos Shift At Midnight, Five Nights At Freddy's, entre outros de gêneros semelhantes. Nele, você é um atendente da lojinha do Diretório Acadêmico da Computação e precisa atender os alunos que ficaram trabalhando durante a madrugada, entretanto, não há apenas alunos circulando pelo Instituto de Informática nesse horário, alguns Doppelgangers também estão presentes se passando por alunos, bem como outros monstros terríveis. Atenda os clientes, verifique suas informações para garantir que são pessoas de verdade, cuide das janelas para o monstro não entrar, reponha os estoques e não deixe A Coisa entrar!

## Funcionalidade extra

A funcionalidade extra que definimos para o projeto foi o _picking_, utilizando um raio a partir do centro da câmera e calculando a colisão desse raio contra objetos interagíveis. A distância máxima desse raio foi determinada testando e ajustando o valor até um ponto satisfátório. Esse mesmo sistema é usado para carregar os produtos de um lugar a outro.

## Contribuições:
Ambos contribuiram de formas parecidas no trabalho, mesclando quais funcionalidades implementariam, mas de forma geral, Nickolas ficou responsável por questões gráficas, enquanto Joel por mecânicas.
Nickolas: Criação do mapa, aplicação do modelo de iluminação Blinn-Phong, efeitos visuais como a neblina externa, movimentação do personagem por delta Time, sistema de estoque e reestoque (reutilizando o Picking gerado pelo Joel) e aplicação das texturas, checagem de informações dos clientes.
Joel: Objetos movíveis na cena (porta e janelas), implementação do caminho dos NPCs via curvas de Bézier cúbicas, implementação inicial do sistema de contorno para destaque da interação, refatoração, criação e comportamento dos clientes.

Ambos participaram da especificação do projeto, escolha de assets e definição de mecânicas.


## Uso de IA:
Ferramentas de geração de código foram amplamente utilizadas neste projeto, e contribuíram de forma bastante efetiva. Utilizamos dos seguintes modelos :
-Geração de código: ChatGPT 6-luna, ChatGPT free, IBM Bob
-Geração e criação de texturas, bem como exportação devida do blender: Claude 5.5 sonet
-Dúvidas sobre implementação: ChatGPT Free;

A IA nos ajudou a acelerar o desenvolvimento do projeto, permitindo que focássemos na especificação da implementação, dando uma descrição detalhada sobre o funcionamento da implementação, e ajustes finos sobre posicionamento, ângulos de câmera, entre outros. O maior defeito encontrado foi na aplicação de neblina, que não estava funcionando como esperado. Importante ressaltar que todo código gerado foi revisado pelos estudantes.

## Tutorial
Como dito na Aplicação Desenvolvida, o jogador têm de cumprir tarefas durante o expediente para não ser morto, sendo elas:
- Não manter a janela fechada por muito tempo, o cheiro do banheiro acima irá acumular, e ao chegar ao máximo, o jogador morrerá sufocado;
- Ao deixar a janela aberta por muito tempo, um monstro será atraído para ela, então o jogador deve mantê-la fechada por um tempo determinado até que o mesmo vá embora, e abrir novamente em seguida;
- Alguns clientes da lojinha são Doppelgangers, seres que visualmente são iguais a um ser humano, mas falham em copiar as informações corretas. Ao chegar um cliente na loja, verifique suas informações no computador e no cartão, se ambas não corresponderem, então o jogador deve recusar o Doppelganger. Caso o jogador aceite até três Doppelgangers, ele será morto.
- Naturalmente, a lojinha não quer perder clientes, então clientes verdadeiros não podem ser recusados. Caso um cliente chegue, e a porta esteja fechada, a loja perde um cliente (independente de ser um Doppelganger ou uma pessoa), então feche as portas apenas quando ver o monstro chegando.
- Um monstro irá aparecer em algum momento do turno, então verifique a câmera externa constantemente para ver sua chegada, ele não irá entrar caso a porta esteje fechada.
- Quando um cliente for aceito, ele irá levar um produto. Vá até o armário, pegue um salgadinho e reponha-o na estante;

## Atalhos
- Movimentação feita através do padrão WASD;
- para interagir com os objetos da cena e outros personagens, tanto o botão esquerdo e direito do mouse funcionam;
- Ao entrar em qualquer modo de câmera, aperte E para sair;
- Por padrão, renderiza com sombras em meia resolução.
- **H**: Modo Debugging, indicando se o personagem é um cliente, o tempo de janela aberta, e outras informações
- **B**: alterna entre sombras em meia resolução, sombras em resolução total, sem sombras em resolução total e sem sombras em meia resolução.

## Arquivos extras e compilação

-- Todos os arquivos necessários estão neste repositório, Se o CMAKE estiver configurado, o código deve compilar e executar corretamente.