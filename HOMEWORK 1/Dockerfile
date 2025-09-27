FROM ubuntu:22.04

ARG DEBIAN_FRONTEND=noninteractive
RUN apt-get update && apt-get install -y build-essential

WORKDIR /scheduler
COPY . .

RUN make

CMD ["./scheduler"]

