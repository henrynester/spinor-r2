
from pathlib import Path
import sys

from google.protobuf.message import DecodeError

# Locate generated Protobuf bindings
SCRIPT_DIR = Path(__file__).resolve().parent
GENERATED_DIR = SCRIPT_DIR / "generated"

sys.path.insert(0, str(GENERATED_DIR))

from person_pb2 import Person


def read_person(filename):
    """Read and deserialize a binary Protobuf message."""

    path = Path(filename)

    if not path.is_file():
        raise FileNotFoundError(
            f"Protobuf file not found: {path}"
        )

    person = Person()

    try:
        person.ParseFromString(path.read_bytes())
    except DecodeError as error:
        raise ValueError(
            f"Invalid Protobuf data: {error}"
        ) from error

    return person


def main():
    filename = "person.bin"

    try:
        person = read_person(filename)

        print("Successfully read Protobuf message!")
        print(f'{person.last}, {person.first} ({person.age})')

    except (FileNotFoundError, ValueError) as error:
        print(f"Error: {error}", file=sys.stderr)
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main())
