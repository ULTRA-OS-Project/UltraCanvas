#!/usr/bin/env bash
# scripts/ci-pull-image.sh - a container image from the first registry that answers.
#
# A CI job that needs an image must not stand or fall with one registry on
# one afternoon. On 2026-12-16 Docker Hub turned the Linux SDK job away twice
# within a minute - "toomanyrequests: too many failed login attempts for
# username or IP address", then "unauthorized: incorrect username or
# password" - although the job logs in nowhere: a hosted runner shares its
# address with thousands of others, and the registry answers for all of them.
# The job's own steps never ran, and a green build read red. Amazon's public
# registry limits pulls by address in the same way, so moving to another
# single registry only moves the problem.
#
# This pulls the same image from several places in turn and stops at the
# first that answers; when none does, it waits and goes round again. The
# image is then tagged with a local name, so the step that uses it does not
# care where it came from:
#
#   scripts/ci-pull-image.sh --as sdk-clean-ubuntu:22.04 \
#       mcr.microsoft.com/mirror/docker/library/ubuntu:jammy \
#       public.ecr.aws/docker/library/ubuntu:22.04 \
#       ubuntu:22.04
#   docker run --rm sdk-clean-ubuntu:22.04 ...
#
# Usage:
#   scripts/ci-pull-image.sh [--rounds N] [--wait SECONDS] --as LOCAL_NAME IMAGE [IMAGE...]
#
#   --as NAME     the local name the image is tagged with (required)
#   --rounds N    times the whole list is gone through (default 3)
#   --wait S      pause after a round in which no registry answered; it grows
#                 by S each time (default 20: 20 s, then 40 s)
#
# The images are the same image by different names, nearest registry first:
# the list is an order of preference, not a choice of content. A hosted
# runner sits in Microsoft's cloud, so mcr.microsoft.com goes first where it
# mirrors the image (of Ubuntu its tag `jammy` is kept current, `22.04` is
# not); public.ecr.aws/docker/library/<name> is Amazon's copy of Docker's
# official images; the bare name is Docker Hub.
#
# Exit status: 0 with the image tagged, 1 when no registry served it in any
# round, 2 for a wrong call. A registry passed over is a GitHub Actions
# warning, the final failure an error. CI_PULL_IMAGE_DOCKER names another
# program to run instead of `docker` (the script's own test).
#
# Version: 1.0.0
# Author: UltraCanvas Framework / ULTRA OS

set -uo pipefail

docker_cmd=${CI_PULL_IMAGE_DOCKER:-docker}
rounds=3
wait_s=20
local_name=""
while [ $# -gt 0 ]; do
    case "$1" in
        --as)     [ $# -ge 2 ] || { echo "ci-pull-image: --as wants a name" >&2; exit 2; }
                  local_name="$2"; shift 2 ;;
        --rounds) [ $# -ge 2 ] || { echo "ci-pull-image: --rounds wants a number" >&2; exit 2; }
                  rounds="$2"; shift 2 ;;
        --wait)   [ $# -ge 2 ] || { echo "ci-pull-image: --wait wants a number of seconds" >&2; exit 2; }
                  wait_s="$2"; shift 2 ;;
        --)       shift; break ;;
        -*)       echo "ci-pull-image: unknown option '$1'" >&2; exit 2 ;;
        *)        break ;;
    esac
done
if [ -z "$local_name" ] || [ $# -eq 0 ]; then
    echo "usage: ci-pull-image.sh [--rounds N] [--wait SECONDS] --as LOCAL_NAME IMAGE [IMAGE...]" >&2
    exit 2
fi
case "$rounds" in ''|*[!0-9]*) echo "ci-pull-image: --rounds wants a number" >&2; exit 2 ;; esac
case "$wait_s" in ''|*[!0-9]*) echo "ci-pull-image: --wait wants a number of seconds" >&2; exit 2 ;; esac
[ "$rounds" -ge 1 ] || rounds=1

for ((round = 1; round <= rounds; round++)); do
    for image in "$@"; do
        if "$docker_cmd" pull --quiet "$image"; then
            if ! "$docker_cmd" tag "$image" "$local_name"; then
                echo "::error::$image was pulled but could not be tagged as $local_name"
                exit 1
            fi
            echo "ci-pull-image: $local_name is $image"
            exit 0
        fi
        echo "::warning::$image could not be pulled (round $round of $rounds); trying the next source"
    done
    if [ "$round" -lt "$rounds" ]; then
        pause=$((round * wait_s))
        echo "::warning::no registry served $local_name in round $round of $rounds; going round again in ${pause} s"
        sleep "$pause"
    fi
done
echo "::error::no registry served $local_name in $rounds rounds: $*"
exit 1
