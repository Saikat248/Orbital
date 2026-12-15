# ORCA output

## Open and browse

- Open ORCA output with **File → Open** or drag it into Orbital. The importer recognizes ORCA output by its contents, so ORCA results can also open from a `.log` file or a file with no extension.
- Use **+** to create an Untitled tab. The next import fills the active blank tab and gives it the filename. If the active tab already contains a molecule, the import opens a new tab. Close tabs individually and confirm before discarding molecule edits.
- In desktop builds with libssh, **File → Open Remote by SFTP…** opens a resizable left sidebar. Sign in with an SSH key or agent, a password, or server prompts such as MFA. Expand remote folders and click an ORCA output to open it. Orbital removes the temporary local download after import and remembers the last successful hostname, username, and port.
- In the WebAssembly build, **File → Open** uses the browser’s file picker.
- **Help → Debug Log** shows the open file’s name, format, and the ORCA version when reported.

## View and edit the molecule

- View single-point geometries and geometry optimization frames in 3D. Left-drag to rotate, right-drag to pan, and scroll to zoom. Use **P** and **N** to step backward and forward through frames.
- Switch between **Ball and Stick** and **Wireframe**, choose Default, VMD CPK, or PyMOL styling, and toggle a dark or white background. Show atom labels with element symbols and indices. Adjust atom and bond radii and atom opacity.
- Click or box-select atoms and bonds. Hold **Cmd** on macOS or **Ctrl** elsewhere to modify a selection. Double-click an atom or bond to highlight its connected fragment.
- Delete selected atoms or bonds from a trajectory frame. Use **Edit → Undo** and **Redo** to review your changes.
- Measure a distance with two atoms, an angle with three, or a dihedral with four. Double-click an atom in measurement mode to start over.

## Analyze results

The **Analysis** menu opens each tool in the resizable analysis sidebar. Each tool uses the corresponding data printed in the ORCA output.

| Tool | Features | Required output |
| --- | --- | --- |
| **Energy Convergence** | Plot energy in Hartree by geometry frame, see the current frame and energy, and click the plot to jump to a frame. | Energies associated with the printed geometries. |
| **Frequency** | Browse mode numbers, vibrational frequencies in cm⁻¹, and IR intensities in km/mol when reported. Select a mode, start or stop animation, and adjust its amplitude. | Vibrational frequencies. Animation also requires normal-mode displacements for the analysis geometry. |
| **IR Spectrum** | Plot individual positive-intensity peaks, hover over a peak to see its mode, frequency, and intensity, and click a peak to animate its mode when displacements are available. | IR intensities paired with the vibrational modes. |
| **Occupation** | Inspect alpha and beta orbital occupations in **Frontier**, **All levels**, and **Table** views. Hover over a level for its energy and occupation. | The orbital energies and any occupations printed for the analysis geometry. |
| **MO** | Browse orbital energies and occupations and render the positive and negative isosurfaces of a selected orbital. Set the cutoff in atomic units and choose **Low**, **Medium**, or **High** quality. Rendered rows are highlighted, and selecting a cached orbital at a cached quality restores its isosurface immediately within the tab. Adjust phase colors and opacity from **View → Isosurface**. | Basis functions and molecular orbital coefficients printed with `PrintBasis` and `PrintMOs`. The MO viewer supports spherical **s**, **p**, and **d** shells. |
| **UV/Vis Spectrum** | Plot oscillator-strength sticks and a smooth Gaussian-broadened curve against wavelength in nm. Adjust the Gaussian FWHM between 0.05 and 1.00 eV. Inspect the transition energies, wavelengths, and oscillator strengths in the **Transitions** tab. | The TD-DFT/TDA electric-dipole absorption table. |

## Export the scene

- Use **File → Export** to save the molecule and any visible orbital isosurface as a PNG or PDF on a white background.
- Preview the crop in the viewport and adjust padding, render size, and appearance. Ball-and-stick and isosurface exports include controls for shininess, brightness, contrast, fill light, light angle, and depth fade.
- The WebAssembly build uses the browser’s save dialog when available and offers a download otherwise.
