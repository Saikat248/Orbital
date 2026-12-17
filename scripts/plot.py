from pathlib import Path

import matplotlib.pyplot as plt
import numpy as np


def read_xyz_trajectory(filename):
    energies = []
    with open(filename, 'r') as file:
        while True:
            # Read number of atoms
            num_atoms_line = file.readline()
            if not num_atoms_line:
                break  # End of file
            try:
                num_atoms = int(num_atoms_line.strip())
            except ValueError:
                print("Unexpected format in number of atoms line.")
                break

            # Read the comment/energy line
            comment_line = file.readline()
            if not comment_line:
                break

            # Assume energy is the last element in the line
            tokens = comment_line.strip().split()
            try:
                energy = float(tokens[-1])
                energies.append(energy)
            except ValueError:
                print("Could not parse energy from:", comment_line)
                continue

            # Skip atom lines
            for _ in range(num_atoms):
                file.readline()
    return energies

filename = Path(__file__).resolve().parents[1] / "data" / "trj.xyz"
energies = read_xyz_trajectory(filename)

# Plotting
plt.plot(range(len(energies)), energies, marker='o')
plt.xlabel('Frame Index')
plt.ylabel('Energy')
plt.title('Energy vs Frame from XYZ Trajectory')
plt.grid(True)
plt.show()
