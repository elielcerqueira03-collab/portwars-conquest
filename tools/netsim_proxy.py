#!/usr/bin/env python3
"""Proxy UDP que simula rede ruim entre clientes e o host do PortWars: Conquest.

Cada cliente fala com o proxy; o proxy repassa ao host com atraso, variacao (jitter)
e perda configuraveis, nos dois sentidos. Funciona com o protocolo ENet sem alteracao.

Uso: python tools/netsim_proxy.py --listen 47830 --target 127.0.0.1:47820 --latency 100 --jitter 20 --loss 5
(latencia em ms por sentido = metade do RTT desejado)
"""
import argparse
import asyncio
import random
import sys


class Link:
    def __init__(self, args):
        self.lat = args.latency / 1000.0
        self.jit = args.jitter / 1000.0
        self.loss = args.loss / 100.0
        self.rnd = random.Random(args.seed)
        self.sent = self.dropped = 0

    def delay(self):
        return max(0.0, self.lat + self.rnd.uniform(-self.jit, self.jit))

    def drop(self):
        d = self.rnd.random() < self.loss
        self.dropped += d
        self.sent += 1
        return d


class Upstream(asyncio.DatagramProtocol):
    """Socket por cliente em direcao ao host."""

    def __init__(self, proxy, client_addr):
        self.proxy, self.client_addr, self.transport = proxy, client_addr, None

    def connection_made(self, transport):
        self.transport = transport

    def datagram_received(self, data, addr):
        if self.proxy.link.drop():
            return
        loop = asyncio.get_running_loop()
        loop.call_later(self.proxy.link.delay(), self.proxy.transport.sendto, data, self.client_addr)


class Proxy(asyncio.DatagramProtocol):
    def __init__(self, link, target):
        self.link, self.target, self.transport = link, target, None
        self.ups = {}

    def connection_made(self, transport):
        self.transport = transport

    def datagram_received(self, data, addr):
        loop = asyncio.get_running_loop()
        up = self.ups.get(addr)
        if up is None:
            up = Upstream(self, addr)
            self.ups[addr] = up
            loop.create_task(self._open(up, data))
            return
        self._forward(up, data)

    async def _open(self, up, first):
        loop = asyncio.get_running_loop()
        await loop.create_datagram_endpoint(lambda: up, remote_addr=self.target)
        self._forward(up, first)

    def _forward(self, up, data):
        if self.link.drop():
            return
        loop = asyncio.get_running_loop()
        loop.call_later(self.link.delay(), lambda: up.transport and up.transport.sendto(data))


async def main_async(args):
    host, port = args.target.rsplit(":", 1)
    link = Link(args)
    loop = asyncio.get_running_loop()
    transport, proto = await loop.create_datagram_endpoint(lambda: Proxy(link, (host, int(port))), local_addr=("127.0.0.1", args.listen))
    print("proxy em 127.0.0.1:%d -> %s (lat %d ms, jitter %d ms, perda %.1f%%)" % (args.listen, args.target, args.latency, args.jitter, args.loss), flush=True)
    try:
        waited = 0.0
        while waited < args.duration:
            await asyncio.sleep(5)
            waited += 5
            print("proxy: %d pacotes, %d descartados (%.1f%%)" % (link.sent, link.dropped, 100.0 * link.dropped / max(1, link.sent)), flush=True)
    finally:
        print("proxy: %d pacotes, %d descartados" % (link.sent, link.dropped), flush=True)
        transport.close()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--listen", type=int, default=47830)
    ap.add_argument("--target", default="127.0.0.1:47820")
    ap.add_argument("--latency", type=float, default=50)
    ap.add_argument("--jitter", type=float, default=0)
    ap.add_argument("--loss", type=float, default=0)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--duration", type=float, default=600)
    args = ap.parse_args()
    asyncio.run(main_async(args))
    return 0


if __name__ == "__main__":
    sys.exit(main())
