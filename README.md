# mc_staubli_val3
Interface between [Staubli TX2_60 and TX2](https://www.staubli.com/fr/fr/robotics/produits/robots-industriels/tx2-60.html) and [mc_rtc](https://jrl-umi3218.github.io/mc_rtc).

## 1. Required dependencies

- [mc_rtc](https://jrl-umi3218.github.io/mc_rtc/)
- staubli_description
  - robot_module : https://github.com/isri-aist/staubli_description
- mc_staubli
  - robot_module : https://github.com/isri-aist/mc_staubli

- Motion and Velocity Addons for VAL3

## 2. Install dependencies

To setup the project, you need to import mc_rtc_server val3 project.

To do so, open `mc_rtc_server` from the `val3` folder contained in this repository.

Once you've done that, you can upload it to your robot and run it.

After running it, Turn on the robot, check automatic mode and press play/pause button. You can now run mc_rtc controller.

* Settings :
  - Speed: 20% (Jitters have been observed with higher speed)


## 3. Install this project

### Build instructions

```
$ git clone https://github.com/isri-aist/mc_staubli_val3
$ cd mc_staubli_val3
$ mkdir build
$ cd build
$ cmake ..
$ make
$ sudo make install
```

### Set memory limits

Make sure user account has sufficient memory limits.

Edit `/etc/security/limits.conf` by adding the following line :

```
USERNAME - memlock 1000000000
```

Then log-out and log-in or reboot, to confirm the new limit :

```bash
ulimit -l
```

* From devcontainer
  
In order to control the real robot when building with mc-rtc-superbuild devcontainer you need to add the following lines to the ```runArgs``` section in order to set the memory limits.

```json
// devcontainer.json
{
  "runArgs": [
    "--ulimit",
    "memlock=1000000000:1000000000"
  ]
}
```

###  The path set to the ROS library

`MCControlStaubli` will not pick up ROS libraries. If you're using `mc_rtc`'s ROS plugin, create a file with content: `/etc/ld.so.conf.d/ros.conf`
```
/opt/ros/${ROS_DISTRO}/lib
```
Run the following command after this change:
```
$ sudo ldconfig
```

## 4. Usage
To use the interface and connect to a real robot run

```
$ MCControlStaubli --help

 MCControlStaubli options:
  --help                Display help message
  -f [ --conf ] arg     Configuration file

$ MCControlStaubli -f <mc_rtc_configuration_file.conf>
```

Where <mc_rtc_configuration_file.yaml> is based on (e.g).

 `<INSTALL_PREFIX>/etc/mc_rtde/<robot>.yaml` --> `/usr/local/etc/mc_rtde/mc_rtc_staubli.yaml`

Your mc_rtc configuration file (`~/.config/mc_rtc/mc_rtc.yaml`) should contain the following lines:

```yaml
MainRobot: staubli_tx2_60
#MainRobot: staubli_tx60
Enabled: YourController
Timestep: 0.001

# Set a LogPolicy suitable for real-time
LogPolicy : threaded

# Interface specific parameters (mc_staubli_val3)
STAUBLI_VAL3:
  ControlMode: Position # Can be: Position/Velocity/Torque

  staubli_tx60: # Name of the robot in the controller
    ip: "localhost"

  staubli_tx2_60: # Name of the robot in the controller
    ip: "172.16.0.52"

```

Run the program:

```bash
$ MCControlStaubli
```

You can also provide an additional configuration file (to swap between different network configurations easily for example):

```bash
$ MCControlStaubli -f conf.yaml
```

## Toubleshooting

* Known issue

It may happen that some libraries are not found due to the high priviligies given for real-time scheduling. To overcome it, please consider running the following commands :

```bash
echo "$HOME/workspace/src/catkin_data_ws/install/lib" | sudo tee -a /etc/ld.so.conf.d/mc_rtc_ros.conf
echo "$HOME/workspace/install/lib" | sudo tee -a /etc/ld.so.conf.d/mc_rtc.conf
echo "/opt/ros/humble/lib" | sudo tee -a /etc/ld.so.conf.d/ros2.conf
```

Then run the following command :

```bash
sudo ldconfig
```

* Segfault

We noticed that a segfault happens when using `rmw_cyclonedds_cpp` as RMW.

Please consider using the following one :

```bash
export RMW_IMPLEMENTATION=rmw_fastrtps_cpp
```
