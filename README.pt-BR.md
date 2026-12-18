# Plataforma de Automação Residencial

[English](README.md) | **Português (Brasil)**

Plataforma de automação residencial conectada à nuvem, integrando um backend em Python, comunicação MQTT e controle embarcado por radiofrequência. Desenvolvida para operar remotamente ventiladores, luzes e um portão existentes, sem expor diretamente o controlador residencial à internet.

> **Status:** protótipo funcional em desenvolvimento. O broker e a infraestrutura TLS estão na AWS EC2; a API e o banco de dados ainda são executados localmente. O frontend web e a implantação da API em produção estão planejados.

## Arquitetura

```mermaid
flowchart LR
    Client[Cliente da API] -->|HTTP / JWT| API[FastAPI]
    API --> DB[(PostgreSQL)]
    API <-->|MQTT / TLS| Broker[Mosquitto na EC2]
    Broker <-->|MQTT / TLS| ESP[ESP8266]
    ESP --> RF[CC1101 / 433 MHz]
    RF --> Devices[Ventiladores, luzes, portão]
```

O controlador estabelece uma conexão de saída com o broker, dispensando o redirecionamento de portas de entrada na rede residencial. NGINX e Certbot fornecem a infraestrutura HTTPS na EC2; a configuração do proxy reverso para o FastAPI é uma etapa futura.

## Destaques técnicos

| Área | Implementação |
|---|---|
| Backend | FastAPI, validação com Pydantic, SQLAlchemy, PostgreSQL 18 e migrações com Alembic |
| Mensageria | Correlação de comandos MQTT por UUID, expiração, respostas assíncronas e disponibilidade com mensagens retidas |
| Segurança | Hash de senhas com Argon2id, autenticação JWT, autorização específica para o portão, limitação de tentativas de login, TLS e ACLs por tópico |
| Infraestrutura | AWS EC2, Ubuntu, Mosquitto, NGINX, Let's Encrypt e script de renovação de certificados |
| Sistemas embarcados | ESP8266, Arduino C++, transmissão RF com CC1101, atualizações OTA e supressão de duplicatas com cache limitado |

## Ciclo de vida de um comando

1. Um cliente autenticado envia um comando ao FastAPI.
2. A API registra um identificador e publica uma mensagem MQTT não retida com prazo de validade, retornando HTTP 202.
3. O controlador valida o comando e transmite o sinal RF.
4. Uma resposta MQTT correlacionada atualiza o rastreamento do comando no backend.
5. O cliente consulta o resultado independentemente da requisição original.

Uma resposta `transmitted` confirma a transmissão RF, **não o estado físico do dispositivo**. Comandos sem confirmação passam para `unconfirmed`; comandos do portão não devem ser reenviados automaticamente. O MQTT não garante execução exatamente uma vez.

## Visão geral da API

| Método | Endpoint | Finalidade |
|---|---|---|
| GET | `/health` | Saúde da API e conexão com o broker |
| POST | `/auth/login` | Obter token de acesso |
| GET | `/auth/me` | Usuário atual e permissões |
| POST | `/devices/commands` | Enviar comando de um cômodo |
| GET | `/devices/commands/{command_id}` | Consultar resultado do comando |
| GET | `/devices/controller/status` | Disponibilidade do controlador em cache |
| POST | `/devices/gate/activate` | Acionar portão com permissão adicional |
| POST | `/devices/ping` | Ping de diagnóstico |

Os endpoints de dispositivos exigem um bearer token. A documentação interativa da API está disponível em `/docs` no servidor de desenvolvimento.

## Estrutura do repositório

```text
backend/          Aplicação FastAPI, migrações e configuração Compose do banco
firmware/         Controlador ESP8266 e modelo de configuração
infrastructure/   Broker, NGINX, script de certificados e orientações AWS
docs/             Arquitetura, protocolo, segurança e planejamento
```

## Desenvolvimento local

Pré-requisitos: Python 3.14 (versão utilizada no desenvolvimento), Docker com Compose e acesso a um broker MQTT configurado. Execute na raiz do repositório usando PowerShell:

```powershell
cd backend
python -m venv .venv
.\.venv\Scripts\Activate.ps1
pip install -r requirements.txt
Copy-Item .env.example .env
Copy-Item .env.postgres.example .env.postgres
```

Configure as credenciais do broker e do banco, além de um segredo JWT exclusivo, nos arquivos privados de ambiente. `DB_PASSWORD` e `POSTGRES_PASSWORD` devem corresponder. Gere um segredo com `python -c "import secrets; print(secrets.token_urlsafe(48))"`.

```powershell
docker compose up -d
alembic upgrade head
python -m app.scripts.create_admin
uvicorn app.main:app --reload
```

Acesse `http://127.0.0.1:8000/docs`. O banco utiliza a porta 5433 no host. Utilize apenas um worker da API enquanto o rastreamento de comandos permanecer em memória.

Para o firmware, copie `secrets.example.h` para `secrets.h` na pasta do sketch e configure Wi-Fi, MQTT, OTA e os parâmetros RF do seu hardware. Compile com o ambiente Arduino para ESP8266 e as bibliotecas necessárias. Consulte a [configuração da infraestrutura](infrastructure/README.md) para preparar o broker. Nunca versione credenciais ou chaves privadas.

## Decisões arquiteturais e limitações atuais

- O rastreamento de comandos e a limitação de requisições em memória simplificam o protótipo, mas não compartilham estado entre workers nem persistem após reinicializações.
- Os dispositivos RF não fornecem confirmação do estado físico; a disponibilidade MQTT não comprova a execução de comandos.
- A interface HTTP local legada não passa pela autenticação da API e precisa ser protegida ou removida antes do uso em produção.
- Sessões de renovação de tokens, auditoria persistente, testes automatizados, frontend e implantação em produção ainda estão pendentes.

## Documentação técnica

- [Arquitetura](docs/architecture.md)
- [Protocolo MQTT](docs/mqtt-protocol.md)
- [Modelo de segurança](docs/security.md)
- [Planejamento](docs/roadmap.md)
- [Infraestrutura](infrastructure/README.md)

A documentação técnica complementar está em inglês.

## Próximas etapas

Testes automatizados e regressão no hardware; rotação e revogação de refresh tokens; auditoria de comandos; frontend autenticado; reforço da segurança do firmware; implantação HTTPS da API e integração contínua. Infraestrutura como código e estado distribuído de comandos são evoluções possíveis, conforme as necessidades operacionais.
