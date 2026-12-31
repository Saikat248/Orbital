# Orbital features

## General features

### Open and browse molecules

- Orbital starts with an empty workspace. Use **File → Open**, drag a file into the window, or pass a path on the desktop command line. Open single-frame or multi-frame XYZ, ORCA and Q-Chem outputs, single-grid Gaussian cube files (`.cube` or `.cub`), and Gaussian wavefunction files (`.wfn`). ORCA and Q-Chem outputs are recognized by their contents, so files with extensions such as `.log` can also open.
- Use **+** to create an Untitled tab. The next file import fills the active blank tab. If the active tab already contains a molecule, the import opens a new tab. Orbital asks before closing a tab with molecule edits.
- In desktop builds with libssh, **File → Open Remote by SFTP…** opens a resizable file browser. Sign in with an SSH key or agent, a password, or server prompts such as MFA. Orbital removes the temporary download after import and remembers the last successful hostname, username, and port.
- The WebAssembly build supports drag-and-drop and uses the browser’s file picker for **File → Open**. **Help → Debug Log** shows the open file’s name, format, and the ORCA or Q-Chem version when reported.

### View and inspect molecules

- Left-drag to rotate, right-drag to pan, and scroll to zoom. In the browser, pinch with two fingers over the molecule to zoom. Use **P** and **N** to step backward and forward through trajectory frames.
- Switch between **Ball and Stick** and **Wireframe**, choose **Default**, **VMD CPK**, or **PyMOL** styling, and toggle a dark or white background. Show atom labels with element symbols and indices. Adjust atom and bond radii and atom opacity.
- Orbital infers bonds from interatomic distances and covalent radii. For large, opaque ball-and-stick molecules, it uses batched rendering during camera motion.
- Open a Gaussian cube file to view its positive and negative isosurfaces alongside the molecular geometry. Use **View → Isosurface** to adjust the cutoff, phase colors, and opacity.
- Measure distances in ångströms with two atoms, bond angles with three, or dihedral angles with four. Double-click an atom in measurement mode to start over.

### Edit, copy, and generate input

- Click or box-select atoms and bonds. Hold **Cmd** on macOS or **Ctrl** elsewhere to modify a selection. Double-click an atom or bond to highlight its connected fragment.
- Delete selected atoms or bonds from a trajectory frame. Use **Edit → Undo** and **Redo** to review your changes.
- Use **Edit → Copy** or **Ctrl+C** (**Cmd+C** on macOS) to copy selected atoms as XYZ. Selected bonds contribute both endpoints. Use **Edit → Paste** or **Ctrl+V** (**Cmd+V** on macOS) to load clipboard XYZ into the active blank tab or a new Untitled tab.
- **Extension → Coordinates…** captures the displayed geometry in an editable, aligned XYZ document. Coordinates are in ångströms and the second line is `XYZ coordinate from Orbital`. **Copy coordinates** includes your edits.
- **Extension → Q-Chem → Input** and **Extension → ORCA → Input** generate editable B3LYP/def2-SVP geometry optimization templates from the selected trajectory frame. Edit the charge, spin multiplicity, settings, or coordinates in place, then select **Copy input**.

### Export the scene

- Use **File → Export** to save the molecule and any visible isosurface as a PNG or PDF on a white background.
- Preview the crop in the viewport and adjust padding and render size. Ball-and-stick and isosurface exports include controls for shininess, brightness, contrast, fill light, light angle, and depth fade.
- The WebAssembly build uses the browser’s save dialog when available and offers a download otherwise.

## Q-Chem and ORCA output features

Open single-point results, optimization trajectories, vibrational analyses, orbital data, and electronic excitation spectra from either program. The **Analysis** menu opens each tool in a resizable sidebar. The tools use the data available in the output.

| Tool | Features |
| --- | --- |
| **Trajectory** | Browse geometry frames and plot convergence energies in Hartree. For Q-Chem outputs with RMS gradients, plot those values in Hartree per bohr. Read the values for the current frame and click either plot to jump to a frame. |
| **Frequency** | Browse mode numbers, frequencies in cm⁻¹, and IR intensities in km/mol when reported. Select a mode, start or stop animation, and adjust its amplitude. Animation requires printed normal-mode displacements. |
| **IR Spectrum** | Plot individual peaks with positive frequencies and intensities. Hover over a peak to see its mode, frequency, and intensity, and click it to animate the mode when displacements are available. |
| **Occupation** | Inspect alpha and beta orbital energies and occupations in **Frontier**, **All levels**, and **Table** views. Hover over a level to see its energy and occupation when known. |
| **MO** | Browse orbital energies and occupations and render the positive and negative isosurfaces of a selected orbital. Set the cutoff in atomic units and choose **Low**, **Medium**, or **High** quality. Rendered rows are highlighted, and cached surfaces can be reopened within the same tab. Adjust phase colors and opacity from **View → Isosurface**. |
| **UV/Vis Spectrum** | Plot oscillator-strength sticks and a Gaussian-broadened curve against wavelength in nm. Adjust the Gaussian FWHM from 0.05 to 1.00 eV. Hover over a transition or use the **Transitions** tab to inspect its energy, wavelength, and oscillator strength. |

The MO viewer supports spherical **s**, **p**, and **d** shells. Print basis functions and MO coefficients with `PRINT_GENERAL_BASIS TRUE` and `SCF_FINAL_PRINT 2` in Q-Chem, or `PrintBasis` and `PrintMOs` in ORCA.

For UV/Vis, Q-Chem provides TDDFT or TDA excitation energies and oscillator strengths. Orbital uses full TDDFT results when both sets are present. ORCA provides the electric-dipole absorption table from TD-DFT or TDA.

### Sample outputs

| Feature | Q-Chem | ORCA |
| --- | --- | --- |
| Optimization trajectory | [Benzene optimization](data/qchem/qchem-benzene-opt.out) | [Transition-state optimization](data/orca/result.out) |
| Vibrations and IR | [Benzene frequencies](data/qchem/qchem-benzene-freq.out) | [Transition-state frequencies](data/orca/result.out) |
| Occupations and MO isosurfaces | [Printed molecular orbitals](data/qchem/qchem-print-mo.out) | [Benzene orbitals](data/orca/benzene.out) |
| UV/Vis | [Benzene excitations](data/qchem/qchem-benzene-uv.out) | [Benzene absorption](data/orca/benzene-uv.out) |

## QTAIM analysis

Open a Gaussian wavefunction (`.wfn`) or a single-grid cube containing total electron density in electrons per cubic bohr. If the cube header does not identify the field, Orbital asks you to confirm that it contains total electron density.

- **Analysis → QTAIM → Critical Points** finds density maxima (3,−3), bond critical points (3,−1), and ring critical points (3,+1). The sidebar lists each point’s density and coordinates in ångströms. Select a row to highlight its point in the viewport or use **Show** to isolate a point type. Use **Trace bond paths** to follow the density gradient from bond critical points toward density maxima on both sides.
- **Analysis → QTAIM → NCI** plots the reduced density gradient (RDG) against signed electron density, `sign(λ₂)ρ`, to inspect noncovalent interactions. Choose the grid resolution for wavefunction inputs. Enable **Show NCI surface** to display an RDG isosurface colored by signed density, with controls for the RDG isovalue, opacity, and color range.

Try either tool with the [sample wavefunction](data/rs_conf4.wfn).
