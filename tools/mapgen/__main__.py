import sys
from tools.mapgen import run
sys.exit(run(check_only="--check" in sys.argv[1:]))
