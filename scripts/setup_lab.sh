
# Setup the lab's namespaces
sudo ip netns add ns-a
sudo ip netns add ns-b
echo "Namespaces setup!"

# Setup the links between them
sudo ip link add name veth-a1 netns ns-a type veth peer veth-b1 netns ns-b
sudo ip link add name veth-a2 netns ns-a type veth peer veth-b2 netns ns-b
echo "Link's setup!"

# Setup their IP address on their Veth interfaces
sudo ip -n ns-a address add 10.1.0.1/24 dev veth-a1
sudo ip -n ns-a address add 10.2.0.1/24 dev veth-a2
sudo ip -n ns-b address add 10.1.0.2/24 dev veth-b1
sudo ip -n ns-b address add 10.2.0.2/24 dev veth-b2
echo "IP addresses setup!"


# loops set to UP
sudo ip -n ns-a link set lo up
sudo ip -n ns-b link set lo up
echo "Loops setup!"

# veths set to up
sudo ip -n ns-a link set veth-a1 up
sudo ip -n ns-a link set veth-a2 up
sudo ip -n ns-b link set veth-b1 up
sudo ip -n ns-b link set veth-b2 up
