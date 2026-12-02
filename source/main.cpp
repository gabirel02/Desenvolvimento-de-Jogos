#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <random>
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

const int SALA_INICIO_TIROS = 2;
const int SALA_INICIO_VENTO = 3;
const int SALA_DOIS_INIMIGOS = 4;
const float VELOCIDADE_INIMIGO = 120.0f;
const float INTERVALO_RECALCULO = 0.5f;
const float DISTANCIA_MINIMA_INIMIGO = 5.0f * TILE_SIZE;

const float INTERVALO_TIRO = 2.0f;
const float VELOCIDADE_PROJETIL = 300.0f;
const float ALCANCE_TIRO = 8.0f * TILE_SIZE;
const float FORCA_VENTO = 120.0f;

struct Jogador {
    RigidBody2D corpo;
    Collision2D forma;
    int vidas = VIDAS_INICIAIS;
    int pontos = 0;
    float invulneravel = 0.0f;
    bool noVento = false;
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
    float tempoParaAtirar = INTERVALO_TIRO;
};

struct Projetil {
    EntityId id = 0;
    RigidBody2D corpo;
    Collision2D forma;
    bool ativo = true;
};

struct Vento {
    EntityId id = 0;
    Vector2D posicao;
    Collision2D forma;
    Vector2D direcao;
    bool ativo = false;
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
    const Jogador& jogador, GerenteColisao& gerente, int sala) {
    inimigos.clear();
    const int quantidade = (sala >= SALA_DOIS_INIMIGOS) ? 2 : 1;
    for (int i = 0; i < quantidade; ++i) {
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

void posicionarVento(Vento& vento, const TileMap& mapa, unsigned semente, int sala) {
    vento.ativo = (sala >= SALA_INICIO_VENTO);
    if (!vento.ativo) {
        return;
    }

    int col = 0;
    int row = 0;
    mapa.randomEmptyCell(col, row);
    vento.posicao = mapa.toWorld(col, row);
    vento.forma.halfExtents = Vector2D(1.5f * TILE_SIZE, 1.5f * TILE_SIZE);

    const Vector2D direcoes[4] = {
        Vector2D(1.0f, 0.0f), Vector2D(-1.0f, 0.0f),
        Vector2D(0.0f, 1.0f), Vector2D(0.0f, -1.0f)
    };
    std::mt19937 gerador(semente);
    vento.direcao = direcoes[gerador() % 4];
}

void iniciarSala(TileMap& mapa, Jogador& jogador, Saida& saida, std::vector<Item>& itens,
    std::vector<Inimigo>& inimigos, std::vector<Projetil>& projeteis, Vento& vento,
    GerenteColisao& gerente, unsigned semente, int sala) {
    gerarSala(mapa, semente);
    posicionarJogador(jogador, mapa);
    jogador.noVento = false;
    posicionarSaida(saida, mapa, jogador);
    posicionarItens(itens, mapa, jogador, saida, gerente);
    posicionarInimigos(inimigos, mapa, jogador, gerente, sala);
    posicionarVento(vento, mapa, semente, sala);
    projeteis.clear();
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

void atualizarJogador(Jogador& jogador, const TileMap& mapa, const Vento& vento) {
    jogador.corpo.velocity = lerDirecao() * VELOCIDADE_JOGADOR;
    if (jogador.noVento) {
        jogador.corpo.velocity += vento.direcao * FORCA_VENTO;
    }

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

void atirar(Inimigo& inimigo, const Jogador& jogador, std::vector<Projetil>& projeteis,
    GerenteColisao& gerente) {
    inimigo.tempoParaAtirar -= DT;
    if (inimigo.tempoParaAtirar > 0.0f) {
        return;
    }

    const Vector2D ate = jogador.corpo.position - inimigo.corpo.position;
    if (ate.length_squared() <= 0.0f || ate.length() > ALCANCE_TIRO) {
        return;
    }

    Projetil tiro;
    tiro.id = gerente.novoId();
    tiro.forma.halfExtents = Vector2D(8.0f, 8.0f);
    tiro.corpo.position = inimigo.corpo.position;
    tiro.corpo.velocity = ate.normalized() * VELOCIDADE_PROJETIL;
    projeteis.push_back(tiro);

    inimigo.tempoParaAtirar = INTERVALO_TIRO;
}

void atualizarProjeteis(std::vector<Projetil>& projeteis, const TileMap& mapa) {
    projeteis.erase(std::remove_if(projeteis.begin(), projeteis.end(),
        [](const Projetil& tiro) { return !tiro.ativo; }),
        projeteis.end());

    for (Projetil& tiro : projeteis) {
        tiro.corpo.integrate(DT);
        if (colideComParede(mapa, tiro.forma, tiro.corpo.position)) {
            tiro.ativo = false;
        }
    }
}

void atualizarInimigo(Inimigo& inimigo, const Jogador& jogador, const TileMap& mapa,
    std::vector<Projetil>& projeteis, GerenteColisao& gerente, int sala) {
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

    if (sala >= SALA_INICIO_TIROS) {
        atirar(inimigo, jogador, projeteis, gerente);
    }
}

void registrarTudo(GerenteColisao& gerente, const Jogador& jogador, const Saida& saida,
    const std::vector<Item>& itens, const std::vector<Inimigo>& inimigos,
    const std::vector<Projetil>& projeteis, const Vento& vento) {
    gerente.limpar();
    gerente.registrar(PLAYER_ID, jogador.forma, jogador.corpo.position);
    gerente.registrar(saida.id, saida.forma, saida.posicao);
    if (vento.ativo) {
        gerente.registrar(vento.id, vento.forma, vento.posicao);
    }
    for (const Projetil& tiro : projeteis) {
        if (tiro.ativo) {
            gerente.registrar(tiro.id, tiro.forma, tiro.corpo.position);
        }
    }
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

Projetil* procurarProjetil(std::vector<Projetil>& projeteis, EntityId id) {
    for (Projetil& tiro : projeteis) {
        if (tiro.id == id) {
            return &tiro;
        }
    }
    return nullptr;
}

bool tratarColisoes(const std::vector<ParColisao>& pares, Jogador& jogador, const Saida& saida,
    std::vector<Item>& itens, const std::vector<Inimigo>& inimigos,
    std::vector<Projetil>& projeteis, const Vento& vento) {
    bool chegouNaSaida = false;
    jogador.noVento = false;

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

        if (vento.ativo && outro == vento.id) {
            jogador.noVento = true;
            continue;
        }

        if (ehInimigo(inimigos, outro)) {
            levarDano(jogador);
            continue;
        }

        Projetil* tiro = procurarProjetil(projeteis, outro);
        if (tiro != nullptr) {
            levarDano(jogador);
            tiro->ativo = false;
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

void desenharVento(sf::RenderWindow& janela, const Vento& vento) {
    if (!vento.ativo) {
        return;
    }

    const Vector2D meio = vento.forma.halfExtents;
    sf::RectangleShape area(sf::Vector2f(meio.x * 2.0f, meio.y * 2.0f));
    area.setOrigin(meio.x, meio.y);
    area.setPosition(vento.posicao.x, vento.posicao.y);
    area.setFillColor(sf::Color(120, 200, 255, 60));
    janela.draw(area);

    const float angulo = std::atan2(vento.direcao.y, vento.direcao.x) * 180.0f / 3.14159265f + 90.0f;
    for (int i = -1; i <= 1; ++i) {
        sf::CircleShape seta(12.0f, 3);
        seta.setOrigin(12.0f, 12.0f);
        seta.setRotation(angulo);
        seta.setPosition(vento.posicao.x + i * TILE_SIZE * vento.direcao.y,
            vento.posicao.y - i * TILE_SIZE * vento.direcao.x);
        seta.setFillColor(sf::Color(170, 225, 255, 160));
        janela.draw(seta);
    }
}

void desenharProjeteis(sf::RenderWindow& janela, const std::vector<Projetil>& projeteis) {
    for (const Projetil& tiro : projeteis) {
        const float raio = tiro.forma.halfExtents.x;
        sf::CircleShape bola(raio);
        bola.setOrigin(raio, raio);
        bola.setPosition(tiro.corpo.position.x, tiro.corpo.position.y);
        bola.setFillColor(sf::Color(255, 140, 40));
        janela.draw(bola);
    }
}

void desenharPlacar(sf::RenderWindow& janela, const sf::Font& fonte, int sala, const Jogador& jogador) {
    const std::string linha = "Sala: " + std::to_string(sala) +
        "     Vidas: " + std::to_string(jogador.vidas) +
        "     Pontos: " + std::to_string(jogador.pontos);
    sf::Text texto(linha, fonte, 32);
    texto.setFillColor(sf::Color::White);
    texto.setOutlineColor(sf::Color::Black);
    texto.setOutlineThickness(2.0f);
    texto.setPosition(16.0f, 10.0f);
    janela.draw(texto);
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

    Vento vento;
    vento.id = gerente.novoId();

    std::vector<Item> itens;
    std::vector<Inimigo> inimigos;
    std::vector<Projetil> projeteis;

    sf::Font fonte;
    const bool temFonte = fonte.loadFromFile("arial.ttf") ||
        fonte.loadFromFile("C:/Windows/Fonts/arial.ttf");

    iniciarSala(mapa, jogador, saida, itens, inimigos, projeteis, vento, gerente, semente, sala);
    atualizarTitulo(janela, sala, jogador);

    while (janela.isOpen()) {
        sf::Event evento;
        while (janela.pollEvent(evento)) {
            if (evento.type == sf::Event::Closed) {
                janela.close();
            }
            if (evento.type == sf::Event::KeyPressed && evento.key.code == sf::Keyboard::R) {
                semente++;
                iniciarSala(mapa, jogador, saida, itens, inimigos, projeteis, vento, gerente, semente, sala);
            }
        }

        if (janela.hasFocus()) {
            atualizarJogador(jogador, mapa, vento);
            for (Inimigo& inimigo : inimigos) {
                atualizarInimigo(inimigo, jogador, mapa, projeteis, gerente, sala);
            }
            atualizarProjeteis(projeteis, mapa);
        }

        registrarTudo(gerente, jogador, saida, itens, inimigos, projeteis, vento);
        const bool chegouNaSaida = tratarColisoes(gerente.verificar(), jogador, saida, itens,
            inimigos, projeteis, vento);

        if (jogador.vidas <= 0) {
            jogador.vidas = VIDAS_INICIAIS;
            jogador.pontos = 0;
            jogador.invulneravel = 0.0f;
            sala = 1;
            semente++;
            iniciarSala(mapa, jogador, saida, itens, inimigos, projeteis, vento, gerente, semente, sala);
        }
        else if (chegouNaSaida) {
            sala++;
            semente++;
            iniciarSala(mapa, jogador, saida, itens, inimigos, projeteis, vento, gerente, semente, sala);
        }

        atualizarTitulo(janela, sala, jogador);

        janela.clear(sf::Color::Black);
        desenharMapa(janela, mapa);
        desenharVento(janela, vento);
        desenharSaida(janela, saida);
        desenharItens(janela, itens);
        desenharInimigos(janela, inimigos);
        desenharProjeteis(janela, projeteis);
        desenharJogador(janela, jogador);
        if (temFonte) {
            desenharPlacar(janela, fonte, sala, jogador);
        }
        janela.display();
    }
    return 0;
}