#include <SFML/Graphics.hpp>
#include <string>
#include <vector>
#include "Dungeon2D.hpp"
#include "TileMap.hpp"
#include "RigidBody2D.hpp"
#include "Collision2D.hpp"
#include "GerenteColisao.hpp"
#include "PathFind.hpp"

const int LARGURA_MAPA = 25;
const int ALTURA_MAPA = 15;

const float DT = 1.0f / 60.0f;
const float VELOCIDADE_JOGADOR = 250.0f;

const int VIDAS_INICIAIS = 3;
const int PONTOS_MOEDA = 10;
const int QUANTIDADE_MOEDAS = 5;
const int QUANTIDADE_ESPINHOS = 3;
const float TEMPO_INVULNERAVEL = 1.0f;

const int QUANTIDADE_INIMIGOS = 1;
const float VELOCIDADE_INIMIGO = 120.0f;
const float INTERVALO_RECALCULO = 0.5f;
const float DISTANCIA_MINIMA_INIMIGO = 5.0f * TILE_SIZE;

struct Jogador {
    RigidBody2D corpo;
    Collision2D forma;
    int vidas = VIDAS_INICIAIS;
    int pontos = 0;
    float invulneravel = 0.0f;
};

struct Saida {
    EntityId id = 0;
    Vector2D posicao;
    Collision2D forma;
};

enum class TipoItem { Moeda, Espinho };

struct Item {
    EntityId id = 0;
    TipoItem tipo = TipoItem::Moeda;
    Vector2D posicao;
    Collision2D forma;
    bool ativo = true;
};

struct Inimigo {
    EntityId id = 0;
    RigidBody2D corpo;
    Collision2D forma;
    std::vector<Vector2D> caminho;
    std::size_t proximoPonto = 0;
    float tempoParaRecalcular = 0.0f;
};

void gerarSala(TileMap& mapa, unsigned semente) {
    Dungeon2D masmorra(LARGURA_MAPA, ALTURA_MAPA);
    masmorra.generate(semente);
    mapa.loadFromDungeon(masmorra);
}

void posicionarJogador(Jogador& jogador, const TileMap& mapa) {
    int col = 0;
    int row = 0;
    mapa.randomEmptyCell(col, row);
    jogador.corpo.position = mapa.toWorld(col, row);
    jogador.corpo.velocity = Vector2D(0.0f, 0.0f);
}

void posicionarSaida(Saida& saida, const TileMap& mapa, const Jogador& jogador) {
    float maiorDistancia = -1.0f;

    for (int tentativa = 0; tentativa < 20; ++tentativa) {
        int col = 0;
        int row = 0;
        mapa.randomEmptyCell(col, row);
        const Vector2D candidata = mapa.toWorld(col, row);
        const float distancia = (candidata - jogador.corpo.position).length_squared();

        if (distancia > maiorDistancia) {
            maiorDistancia = distancia;
            saida.posicao = candidata;
        }
    }
}

Vector2D posicaoLivreLonge(const TileMap& mapa, const Jogador& jogador, const Saida& saida) {
    Vector2D posicao;
    for (int tentativa = 0; tentativa < 50; ++tentativa) {
        int col = 0;
        int row = 0;
        mapa.randomEmptyCell(col, row);
        posicao = mapa.toWorld(col, row);

        const bool longeDoJogador = (posicao - jogador.corpo.position).length() > 2.0f * TILE_SIZE;
        const bool foraDaSaida = !posicao.equals(saida.posicao);
        if (longeDoJogador && foraDaSaida) {
            break;
        }
    }
    return posicao;
}

Item criarItem(TipoItem tipo, Vector2D posicao, GerenteColisao& gerente) {
    Item item;
    item.id = gerente.novoId();
    item.tipo = tipo;
    item.posicao = posicao;
    if (tipo == TipoItem::Moeda) {
        item.forma.halfExtents = Vector2D(12.0f, 12.0f);
    }
    else {
        item.forma.halfExtents = Vector2D(20.0f, 20.0f);
    }
    return item;
}

void posicionarItens(std::vector<Item>& itens, const TileMap& mapa, const Jogador& jogador,
    const Saida& saida, GerenteColisao& gerente) {
    itens.clear();
    for (int i = 0; i < QUANTIDADE_MOEDAS; ++i) {
        itens.push_back(criarItem(TipoItem::Moeda, posicaoLivreLonge(mapa, jogador, saida), gerente));
    }
    for (int i = 0; i < QUANTIDADE_ESPINHOS; ++i) {
        itens.push_back(criarItem(TipoItem::Espinho, posicaoLivreLonge(mapa, jogador, saida), gerente));
    }
}

void posicionarInimigos(std::vector<Inimigo>& inimigos, const TileMap& mapa,
    const Jogador& jogador, GerenteColisao& gerente) {
    inimigos.clear();
    for (int i = 0; i < QUANTIDADE_INIMIGOS; ++i) {
        Inimigo inimigo;
        inimigo.id = gerente.novoId();
        inimigo.forma.halfExtents = Vector2D(20.0f, 20.0f);

        float maiorDistancia = -1.0f;
        for (int tentativa = 0; tentativa < 50; ++tentativa) {
            int col = 0;
            int row = 0;
            mapa.randomEmptyCell(col, row);
            const Vector2D candidata = mapa.toWorld(col, row);
            const float distancia = (candidata - jogador.corpo.position).length();

            if (distancia > maiorDistancia) {
                maiorDistancia = distancia;
                inimigo.corpo.position = candidata;
            }
            if (distancia >= DISTANCIA_MINIMA_INIMIGO) {
                inimigo.corpo.position = candidata;
                break;
            }
        }
        inimigos.push_back(inimigo);
    }
}

void iniciarSala(TileMap& mapa, Jogador& jogador, Saida& saida, std::vector<Item>& itens,
    std::vector<Inimigo>& inimigos, GerenteColisao& gerente, unsigned semente) {
    gerarSala(mapa, semente);
    posicionarJogador(jogador, mapa);
    posicionarSaida(saida, mapa, jogador);
    posicionarItens(itens, mapa, jogador, saida, gerente);
    posicionarInimigos(inimigos, mapa, jogador, gerente);
}

Vector2D lerDirecao() {
    Vector2D direcao(0.0f, 0.0f);
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Left))  direcao.x -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Right)) direcao.x += 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Up))    direcao.y -= 1.0f;
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Down))  direcao.y += 1.0f;

    if (direcao.length_squared() > 0.0f) {
        direcao.normalize();
    }
    return direcao;
}

bool colideComParede(const TileMap& mapa, const Collision2D& forma, const Vector2D& posicao) {
    const AABB caixa = forma.bounds(posicao);

    int colInicio = 0;
    int rowInicio = 0;
    int colFim = 0;
    int rowFim = 0;
    mapa.toIndices(caixa.min, colInicio, rowInicio);
    mapa.toIndices(caixa.max - Vector2D(0.01f, 0.01f), colFim, rowFim);

    for (int row = rowInicio; row <= rowFim; ++row) {
        for (int col = colInicio; col <= colFim; ++col) {
            const bool foraDoMapa = col < 0 || col >= mapa.width() || row < 0 || row >= mapa.height();
            if (foraDoMapa || mapa.isWall(col, row)) {
                return true;
            }
        }
    }
    return false;
}

void atualizarJogador(Jogador& jogador, const TileMap& mapa) {
    jogador.corpo.velocity = lerDirecao() * VELOCIDADE_JOGADOR;

    const Vector2D antes = jogador.corpo.position;
    jogador.corpo.integrate(DT);
    const Vector2D depois = jogador.corpo.position;

    Vector2D posicao(depois.x, antes.y);
    if (colideComParede(mapa, jogador.forma, posicao)) {
        posicao.x = antes.x;
        jogador.corpo.velocity.x = 0.0f;
    }

    posicao.y = depois.y;
    if (colideComParede(mapa, jogador.forma, posicao)) {
        posicao.y = antes.y;
        jogador.corpo.velocity.y = 0.0f;
    }

    jogador.corpo.position = posicao;

    if (jogador.invulneravel > 0.0f) {
        jogador.invulneravel -= DT;
    }
}

void atualizarInimigo(Inimigo& inimigo, const Jogador& jogador, const TileMap& mapa) {
    inimigo.tempoParaRecalcular -= DT;
    if (inimigo.tempoParaRecalcular <= 0.0f) {
        const PathFind buscador(mapa.data(), mapa.width(), mapa.height());
        inimigo.caminho = buscador.findPath(inimigo.corpo.position, jogador.corpo.position);
        inimigo.proximoPonto = (inimigo.caminho.size() > 1) ? 1 : 0;
        inimigo.tempoParaRecalcular = INTERVALO_RECALCULO;
    }

    inimigo.corpo.velocity = Vector2D(0.0f, 0.0f);

    if (inimigo.proximoPonto < inimigo.caminho.size()) {
        const Vector2D alvo = inimigo.caminho[inimigo.proximoPonto];
        const Vector2D ate = alvo - inimigo.corpo.position;

        if (ate.length() < 4.0f) {
            inimigo.proximoPonto++;
        }
        else {
            inimigo.corpo.velocity = ate.normalized() * VELOCIDADE_INIMIGO;
        }
    }

    const Vector2D antes = inimigo.corpo.position;
    inimigo.corpo.integrate(DT);
    const Vector2D depois = inimigo.corpo.position;

    Vector2D posicao(depois.x, antes.y);
    if (colideComParede(mapa, inimigo.forma, posicao)) {
        posicao.x = antes.x;
    }
    posicao.y = depois.y;
    if (colideComParede(mapa, inimigo.forma, posicao)) {
        posicao.y = antes.y;
    }
    inimigo.corpo.position = posicao;
}

void registrarTudo(GerenteColisao& gerente, const Jogador& jogador, const Saida& saida,
    const std::vector<Item>& itens, const std::vector<Inimigo>& inimigos) {
    gerente.limpar();
    gerente.registrar(PLAYER_ID, jogador.forma, jogador.corpo.position);
    gerente.registrar(saida.id, saida.forma, saida.posicao);
    for (const Item& item : itens) {
        if (item.ativo) {
            gerente.registrar(item.id, item.forma, item.posicao);
        }
    }
    for (const Inimigo& inimigo : inimigos) {
        gerente.registrar(inimigo.id, inimigo.forma, inimigo.corpo.position);
    }
}

bool ehInimigo(const std::vector<Inimigo>& inimigos, EntityId id) {
    for (const Inimigo& inimigo : inimigos) {
        if (inimigo.id == id) {
            return true;
        }
    }
    return false;
}

void levarDano(Jogador& jogador) {
    if (jogador.invulneravel <= 0.0f) {
        jogador.vidas -= 1;
        jogador.invulneravel = TEMPO_INVULNERAVEL;
    }
}

Item* procurarItem(std::vector<Item>& itens, EntityId id) {
    for (Item& item : itens) {
        if (item.id == id) {
            return &item;
        }
    }
    return nullptr;
}

bool tratarColisoes(const std::vector<ParColisao>& pares, Jogador& jogador, const Saida& saida,
    std::vector<Item>& itens, const std::vector<Inimigo>& inimigos) {
    bool chegouNaSaida = false;

    for (const ParColisao& par : pares) {
        EntityId outro = 0;
        if (par.a == PLAYER_ID) {
            outro = par.b;
        }
        else if (par.b == PLAYER_ID) {
            outro = par.a;
        }
        else {
            continue;
        }

        if (outro == saida.id) {
            chegouNaSaida = true;
            continue;
        }

        if (ehInimigo(inimigos, outro)) {
            levarDano(jogador);
            continue;
        }

        Item* item = procurarItem(itens, outro);
        if (item == nullptr) {
            continue;
        }

        if (item->tipo == TipoItem::Moeda) {
            jogador.pontos += PONTOS_MOEDA;
            item->ativo = false;
        }
        else {
            levarDano(jogador);
        }
    }
    return chegouNaSaida;
}

void atualizarTitulo(sf::RenderWindow& janela, int sala, const Jogador& jogador) {
    static std::string tituloAtual;
    const std::string titulo = "Masmorra - Sala " + std::to_string(sala) +
        " - Vidas: " + std::to_string(jogador.vidas) +
        " - Pontos: " + std::to_string(jogador.pontos);
    if (titulo != tituloAtual) {
        janela.setTitle(titulo);
        tituloAtual = titulo;
    }
}

void desenharMapa(sf::RenderWindow& janela, const TileMap& mapa) {
    sf::RectangleShape tile(sf::Vector2f(TILE_SIZE, TILE_SIZE));

    for (int row = 0; row < mapa.height(); ++row) {
        for (int col = 0; col < mapa.width(); ++col) {
            if (mapa.isWall(col, row)) {
                tile.setFillColor(sf::Color(70, 70, 90));
            }
            else {
                tile.setFillColor(sf::Color(30, 30, 35));
            }
            tile.setPosition(col * TILE_SIZE, row * TILE_SIZE);
            janela.draw(tile);
        }
    }
}

void desenharSaida(sf::RenderWindow& janela, const Saida& saida) {
    const Vector2D meio = saida.forma.halfExtents;
    sf::RectangleShape porta(sf::Vector2f(meio.x * 2.0f, meio.y * 2.0f));
    porta.setOrigin(meio.x, meio.y);
    porta.setPosition(saida.posicao.x, saida.posicao.y);
    porta.setFillColor(sf::Color(60, 180, 90));
    janela.draw(porta);
}

void desenharItens(sf::RenderWindow& janela, const std::vector<Item>& itens) {
    for (const Item& item : itens) {
        if (!item.ativo) {
            continue;
        }
        const float raio = item.forma.halfExtents.x;
        if (item.tipo == TipoItem::Moeda) {
            sf::CircleShape moeda(raio);
            moeda.setOrigin(raio, raio);
            moeda.setPosition(item.posicao.x, item.posicao.y);
            moeda.setFillColor(sf::Color(240, 200, 40));
            janela.draw(moeda);
        }
        else {
            sf::CircleShape espinho(raio, 3);
            espinho.setOrigin(raio, raio);
            espinho.setPosition(item.posicao.x, item.posicao.y);
            espinho.setFillColor(sf::Color(200, 50, 50));
            janela.draw(espinho);
        }
    }
}

void desenharInimigos(sf::RenderWindow& janela, const std::vector<Inimigo>& inimigos) {
    for (const Inimigo& inimigo : inimigos) {
        const Vector2D meio = inimigo.forma.halfExtents;
        sf::RectangleShape quadrado(sf::Vector2f(meio.x * 2.0f, meio.y * 2.0f));
        quadrado.setOrigin(meio.x, meio.y);
        quadrado.setPosition(inimigo.corpo.position.x, inimigo.corpo.position.y);
        quadrado.setFillColor(sf::Color(170, 60, 200));
        janela.draw(quadrado);
    }
}

void desenharJogador(sf::RenderWindow& janela, const Jogador& jogador) {
    if (jogador.invulneravel > 0.0f && static_cast<int>(jogador.invulneravel * 10.0f) % 2 == 0) {
        return;
    }
    const Vector2D meio = jogador.forma.halfExtents;
    sf::RectangleShape quadrado(sf::Vector2f(meio.x * 2.0f, meio.y * 2.0f));
    quadrado.setOrigin(meio.x, meio.y);
    quadrado.setPosition(jogador.corpo.position.x, jogador.corpo.position.y);
    quadrado.setFillColor(sf::Color(60, 140, 230));
    janela.draw(quadrado);
}

int main() {
    sf::RenderWindow janela(sf::VideoMode(1000, 600), "Masmorra");
    janela.setFramerateLimit(60);

    sf::View camera(sf::FloatRect(0.0f, 0.0f, LARGURA_MAPA * TILE_SIZE, ALTURA_MAPA * TILE_SIZE));
    janela.setView(camera);

    unsigned semente = 1;
    int sala = 1;
    TileMap mapa;
    GerenteColisao gerente;

    Jogador jogador;
    jogador.forma.halfExtents = Vector2D(24.0f, 24.0f);

    Saida saida;
    saida.id = gerente.novoId();

    std::vector<Item> itens;
    std::vector<Inimigo> inimigos;

    iniciarSala(mapa, jogador, saida, itens, inimigos, gerente, semente);
    atualizarTitulo(janela, sala, jogador);

    while (janela.isOpen()) {
        sf::Event evento;
        while (janela.pollEvent(evento)) {
            if (evento.type == sf::Event::Closed) {
                janela.close();
            }
            if (evento.type == sf::Event::KeyPressed && evento.key.code == sf::Keyboard::R) {
                semente++;
                iniciarSala(mapa, jogador, saida, itens, inimigos, gerente, semente);
            }
        }

        if (janela.hasFocus()) {
            atualizarJogador(jogador, mapa);
            for (Inimigo& inimigo : inimigos) {
                atualizarInimigo(inimigo, jogador, mapa);
            }
        }

        registrarTudo(gerente, jogador, saida, itens, inimigos);
        const bool chegouNaSaida = tratarColisoes(gerente.verificar(), jogador, saida, itens, inimigos);

        if (jogador.vidas <= 0) {
            jogador.vidas = VIDAS_INICIAIS;
            jogador.pontos = 0;
            jogador.invulneravel = 0.0f;
            sala = 1;
            semente++;
            iniciarSala(mapa, jogador, saida, itens, inimigos, gerente, semente);
        }
        else if (chegouNaSaida) {
            sala++;
            semente++;
            iniciarSala(mapa, jogador, saida, itens, inimigos, gerente, semente);
        }

        atualizarTitulo(janela, sala, jogador);

        janela.clear(sf::Color::Black);
        desenharMapa(janela, mapa);
        desenharSaida(janela, saida);
        desenharItens(janela, itens);
        desenharInimigos(janela, inimigos);
        desenharJogador(janela, jogador);
        janela.display();
    }
    return 0;
}