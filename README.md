NGINX (pronounced "engine x" or "en-jin-eks") is the world's most popular Web Server,
high performance Load Balancer, Reverse Proxy, API Gateway and Content Cache.

NGINX is free and open source software, distributed under the terms of a simplified
[2-clause BSD-like license](LICENSE).

Enterprise distributions, commercial support and training are available from [F5, Inc](https://www.f5.com/products/nginx).

# How it works
- Modules: built and distributed as static or dynamic modules.
- Configurations: provisioned via text-based config file(s) accepting "Directives".
- Runtime: a "master" process maintains worker processes; workers process HTTP requests.

# Downloading and installing
Stable and Mainline binaries are distributed from official NGINX package repositories.
Linux: add the official package repository and use the native package manager.
Windows: current Windows implementation is at Proof-of-Concept stage, dev/test only.

# Building from source
## Installing dependencies
sudo apt install gcc make
sudo apt install libpcre3-dev zlib1g-dev
sudo apt install libssl-dev   # if TLS is required

## Cloning
git clone https://github.com/nginx/nginx.git

## Configuring the build
auto/configure

## Compiling
make
# binary at objs/nginx; install: sudo make install

# Getting started
- SSL certificates / HTTPS: see nginx.org HTTP/2 docs
- Load balancing, rate limiting, content caching: see official guides

# Asking questions and reporting issues
See [SUPPORT.md](SUPPORT.md).

# Contributing code
See [CONTRIBUTING.md](CONTRIBUTING.md).

# Changelog
See [CHANGES](CHANGES).

# License
[2-clause BSD-like license](LICENSE)
