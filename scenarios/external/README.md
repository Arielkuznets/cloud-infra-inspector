# Example networks

Two AWS networks that were not written for this project. They show that the engine
works on input it was not built around, and they are used in its tests.

Each folder holds an export in AWS's own format: one sub-folder for each region, and
one JSON file for each kind of component.

| Folder | What it is | Source |
|---|---|---|
| `batfish/` | The demo network of Batfish, exported from a real AWS account. Two regions. | [batfish/pybatfish](https://github.com/batfish/pybatfish/tree/1537666eeecf16f05473750691acdaf7ff172c46/jupyter_notebooks/networks/hybrid-cloud/aws_configs), commit `1537666` |
| `terragoat/` | A network that is vulnerable on purpose, for training. One region. | [bridgecrewio/terragoat](https://github.com/bridgecrewio/terragoat/tree/729f8da62c6a85ce4af5ad3d123de97776d954c4/terraform/aws), commit `729f8da` |

## Which servers can be reached from the internet

| Network | Server | Reachable |
|---|---|---|
| `batfish/`, us-east-2 | `i-01602d9efaed4409a` | yes: TCP 22 and TCP 3306 |
| `batfish/`, us-east-2 | `i-04cd3db5124a05ee6` | no: no public address, and no route to the internet |
| `batfish/`, us-west-2 | `i-02cae6eaa9edeed70` | yes: TCP 22 |
| `batfish/`, us-west-2 | `i-0a5d64b8b58c6dd09` | no: no public address, and no route to the internet |
| `terragoat/`, us-west-2 | both servers | yes: TCP 22 and TCP 80 |

The answers for `batfish/` were published by its authors, in the notebook
[Analyzing public and hybrid cloud networks](https://batfish.readthedocs.io/en/latest/notebooks/linked/analyzing-public-and-hybrid-cloud-networks.html).
The answer for `terragoat/` follows from its configuration: both servers have a public
address, a route to the internet, and a security group that is open to everyone on
these two ports.

## License and changes

Both networks are under the Apache License 2.0, in `LICENSE-Apache-2.0.txt`.

- `batfish/`: 11 of the 26 files of each region. The files themselves are unchanged.
- `terragoat/`: the original is Terraform code. It was deployed to moto, a local AWS
  emulator, and exported with the AWS command line. The tags with details of its
  contributors were removed.
