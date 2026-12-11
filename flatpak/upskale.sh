#!/bin/sh
# Upskale's own tree sits beside the BaseApp's, and finish-args point PYTHONPATH and
# UPSKALE_MODEL_DIR at it, so the worker processes Upskale starts find it as well
exec python3 -m upskale "$@"
